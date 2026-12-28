# Cuts the text of a terminal command into the commands it runs, also the ones inside a text that another shell runs.
# It is no hook by itself: guard-bash.ps1 and guard-central.ps1 load it, and both refuse every command without it.
# Tests: tests/hooks/guard-bash.tests.ps1 and tests/hooks/guard-central.tests.ps1. This file is a protected "trava".

# Between quotes, what separates commands is only text. There, each of these turns into a character that no command has,
# and turns back when another shell runs that text.
$script:Separators = ";|&(){}`n`"'``"
$script:FirstStandIn = 0xE000

function ConvertTo-PlainText {
    param([AllowEmptyString()] [string] $Text)
    for ($index = 0; $index -lt $script:Separators.Length; $index++) {
        $Text = $Text.Replace($script:Separators[$index], [char]($script:FirstStandIn + $index))
    }
    return $Text
}

function ConvertFrom-PlainText {
    param([AllowEmptyString()] [string] $Text)
    for ($index = 0; $index -lt $script:Separators.Length; $index++) {
        $Text = $Text.Replace([char]($script:FirstStandIn + $index), $script:Separators[$index])
    }
    return $Text
}

# The escape character of each tool, as a regular expression.
function Get-EscapePattern([string] $Tool) {
    if ($Tool -eq 'PowerShell') { return '`' }
    return '\\'
}

# $( ... ), with the quotes and the parentheses it has inside.
function Get-SubstitutionPattern([string] $Tool) {
    $escape = Get-EscapePattern $Tool
    return '\$\((?>[^()"''' + $escape + ']|' + $escape + '[\s\S]|"(?>' + $escape + '[\s\S]|[^"' + $escape + '])*"|''[^'']*''' +
        '|\((?<open>)|\)(?<-open>))*(?(open)(?!))\)'
}

# The words of one command, as they were written. A text between quotes is one word.
function Get-CommandWords {
    param([AllowEmptyString()] [string] $Text, [string] $Tool)
    return @([regex]::Matches($Text, '(?:"[^"]*"|''[^'']*''|' + (Get-EscapePattern $Tool) + '.|[^\s"''])+') |
            ForEach-Object { $_.Value })
}

# What the program receives for a word: without the quotes and with the separators back.
function Get-WordValue {
    param([AllowEmptyString()] [string] $Word, [string] $Tool)
    return [regex]::Replace($Word, '"([^"]*)"|''([^'']*)''', [System.Text.RegularExpressions.MatchEvaluator] {
            param($quoted)
            if ($quoted.Value[0] -eq "'") { return ConvertFrom-PlainText $quoted.Groups[2].Value }
            $value = ConvertFrom-PlainText $quoted.Groups[1].Value
            if ($Tool -eq 'PowerShell') { return ($value -replace '`n', "`n") -replace '`([\s\S])', '$1' }
            return $value -replace '\\(["\\$`])', '$1'
        })
}

# What comes before the program of a command and still leaves it as the one that runs.
$script:BeforeProgram = '^(?:&\s*|(?:if|while|until|do|then|else|time|exec|nohup|command|env|!)\s+|timeout\s+(?:-\S+\s+)*\S+\s+' +
    '|(?:xvfb-run|stdbuf|Start-Process)\s+(?:-(?:"[^"]*"|''[^'']*''|[^\s"''])*\s+)*' +
    '|[A-Za-z_]\w*=(?:"[^"]*"|''[^'']*''|[^\s"''])*\s+|\$[\w:]+\s*=\s*)+'

# The text that a shell in this command runs, with the tool that reads it, or nothing. The shell is the program itself
# or the one that docker, wsl and the like start.
function Get-ShellScript {
    param($Part)

    $text = $Part.Text -replace $script:BeforeProgram, ''
    if ($text -notmatch '^(?:"[^"]*|''[^'']*|\S*)(?:sh|shell|cmd|eval|iex|Invoke-Expression|docker|podman|wsl|sudo|winpty|xargs|find)(?:\.exe)?["'']?(?=\s|$)') { return }
    $words = @(Get-CommandWords -Text $text -Tool $Part.Tool)
    $values = @($words | ForEach-Object { Get-WordValue -Word $_ -Tool $Part.Tool })
    if ($values.Count -eq 0) { return }
    $names = @($values | ForEach-Object { ($_ -replace '^.*[/\\]', '') -replace '\.exe$', '' })

    $shell = 0
    $last = $values.Count - 1
    $reader = 'Bash'
    if ($names[0] -match '^(?:docker|podman|wsl|sudo|winpty|xargs|find)$') {
        # Without a shell, the program they start comes right after their options, and after "exec" and the container of
        # docker. A name that comes later is only a word of another program, as in xargs grep ctest.
        $wordsBefore = $(if ($names[0] -eq 'find') { -1 } elseif ($names[0] -match '^(?:docker|podman)$') { 2 } else { 0 })
        for ($shell = 1; $shell -le $last -and $names[$shell] -notmatch '^(?:(?:ba|da|z|k)?sh|pwsh|powershell|cmd)$'; $shell++) {
            if ($wordsBefore -ge 0 -and $names[$shell] -match '^(?:ctest|cmake|[\w-]+_(?:tests|seeds))$') {
                return @{ Command = $values[$shell..$last] -join ' '; Tool = $reader }
            }
            if ($values[$shell] -notmatch '^-' -and $values[$shell - 1] -notmatch '^-.*[^-]') { $wordsBefore-- }
        }
        if ($shell -gt $last) { return }
    }
    switch -Regex ($names[$shell]) {
        '^(?:ba|da|z|k)?sh$' {
            for ($index = $shell + 1; $index -le $last; $index++) {
                if ($values[$index] -cmatch '^-[a-zA-Z]*c[a-zA-Z]*$') {
                    while ($index -lt $last -and $values[$index] -match '^-') { $index++ }
                    return @{ Command = $values[$index]; Tool = $reader }
                }
                if ($values[$index] -match '^(?:[-+]o|--rcfile|--init-file)$') { $index++; continue }
                if ($words[$index] -notmatch '^(?:[-+]|\d?[<>]|["''])') { return }
            }
        }
        '^(?:pwsh|powershell)$' {
            $reader = 'PowerShell'
            for ($index = $shell + 1; $index -le $last; $index++) {
                if ($values[$index] -match '^-f(?:i|il|ile)?$') { return }
                # These take a value. The text starts at the first word that is no option, after -Command or without it.
                if ($values[$index] -match '^-(?:e|v|o|i|w|conf|cus)[a-z]*$') { $index++; continue }
                if ($values[$index] -match '^-') { continue }
                return @{ Command = $values[$index..$last] -join ' '; Tool = $reader }
            }
        }
        '^cmd$' {
            for ($index = $shell + 1; $index -lt $last; $index++) {
                if ($values[$index] -match '^//?[ck]$') {
                    return @{ Command = $values[($index + 1)..$last] -join ' '; Tool = $reader }
                }
            }
        }
        '^(?:eval|iex|Invoke-Expression)$' {
            if ($names[$shell] -ne 'eval') { $reader = 'PowerShell' }
            $code = @($values | Select-Object -Skip ($shell + 1) | Where-Object { $_ -ne '-Command' })
            if ($code) { return @{ Command = $code -join ' '; Tool = $reader } }
        }
        default { return }
    }

    # A shell without a script reads it from the input: a here-document of its own, or what the command before the | writes.
    $given = @($words | Select-Object -Skip ($shell + 1) | Where-Object { $_ -match '["'']' })
    if (-not $given -and $Part.Piped) {
        $given = @(Get-CommandWords -Text $Part.Piped -Tool $Part.Tool)
        if ($given[0] -notmatch '^["'']') { $given = @($given | Select-Object -Skip 1) }
    }
    if (-not $given) { return }
    $code = @($given | ForEach-Object { (Get-WordValue -Word $_ -Tool $Part.Tool) -replace '^<+-?', '' }) -join ' '
    return @{ Command = $code; Tool = $reader }
}

# The commands that run inside the double quotes of this one: $( ... ) and, in Bash, ` ... `.
function Get-QuotedSubstitutions {
    param($Part)

    if ((ConvertFrom-PlainText $Part.Text) -notmatch '\$\(|`') { return }
    $pattern = (Get-EscapePattern $Part.Tool) + '[\s\S]|(?<run>' + (Get-SubstitutionPattern $Part.Tool) + ')'
    if ($Part.Tool -ne 'PowerShell') { $pattern += '|(?<run>`(?>\\[\s\S]|[^`\\])*`)' }
    foreach ($quoted in [regex]::Matches($Part.Text, '"([^"]*)"')) {
        foreach ($match in [regex]::Matches((ConvertFrom-PlainText $quoted.Groups[1].Value), $pattern)) {
            if ($match.Groups['run'].Success) { $match.Value -replace '^\$\(|^`|`$|\)$', '' }
        }
    }
}

# Every command of the text, each from its first word: Text, the Tool that reads it, what is Piped into it and whether it
# RunsText, a text given to another shell. The commands inside that text come after it. What only names a command stays
# inside its quotes: a message, a here-document, a here-string. The comments are left out.
function Get-RunParts {
    param([AllowEmptyString()] [string] $Command, [string] $Tool, [int] $Depth = 0)

    if ($Depth -gt 8) { throw 'too many commands inside one another' }
    $escape = Get-EscapePattern $Tool
    $text = $Command -replace '\r\n?', "`n"
    if ($Tool -ne 'PowerShell') {
        # A here-document becomes a text between quotes, double when its delimiter has none, because $( ) runs there.
        $text = [regex]::Replace($text, '(?<!<)(?<head><<-?)\s*(?<quote>["'']?)(?<end>\w+)\k<quote>(?<rest>[^\n]*)(?<body>(?:\n[\s\S]*?)??)\n[ \t]*\k<end>[ \t]*(?=\n|$)',
            [System.Text.RegularExpressions.MatchEvaluator] {
                param($document)
                $body = $document.Groups['body'].Value.TrimStart("`n")
                if ($document.Groups['quote'].Value) { $body = "'" + (ConvertTo-PlainText $body) + "'" }
                else { $body = '"' + $body.Replace('"', [string][char]($script:FirstStandIn + $script:Separators.IndexOf('"'))) + '"' }
                return $document.Groups['head'].Value + $body + $document.Groups['rest'].Value
            })
    }
    $pieces = '@''\n[\s\S]*?\n''@|@"\n[\s\S]*?\n"@|(?<=^|[\s;])#[^\n]*|' + $escape + '[\s\S]|''[^'']*''|"(?>' +
        (Get-SubstitutionPattern $Tool) + '|' + $escape + '[\s\S]|[^"' + $escape + '])*"'
    $text = [regex]::Replace($text, $pieces, [System.Text.RegularExpressions.MatchEvaluator] {
            param($piece)
            $value = $piece.Value
            if ($value[0] -eq '#') { return '' }
            if ($value[0] -eq '@') { $value = [string]$value[1] + $value.Substring(3, $value.Length - 6) + $value[1] }
            if ($value[0] -eq '"' -or $value[0] -eq "'") {
                return [string]$value[0] + (ConvertTo-PlainText $value.Substring(1, $value.Length - 2)) + $value[0]
            }
            if ($value[1] -eq "`n") { return ' ' }
            return [string]$value[0] + (ConvertTo-PlainText $value.Substring(1))
        })
    # A single & runs the program that comes after it in PowerShell, so it stays at the start of the part.
    $text = $text -replace '&&|\|\|', ';' -replace '&', ';&'

    $ends = ';|(){}\n'
    if ($Tool -ne 'PowerShell') { $ends += '`' }
    $previous = ''
    $piped = $false
    foreach ($match in [regex]::Matches(";$text", "(?<end>[$ends])(?<part>[^$ends]*)")) {
        if ($match.Groups['end'].Value -ne "`n") { $piped = $match.Groups['end'].Value -eq '|' }
        $value = $match.Groups['part'].Value.Trim()
        if (-not $value) { continue }
        $part = [pscustomobject]@{ Text = $value; Tool = $Tool; Piped = $(if ($piped) { $previous } else { '' }); RunsText = $false }
        $previous = $value
        $piped = $false
        $script = Get-ShellScript -Part $part
        $part.RunsText = [bool]$script
        $part
        foreach ($inside in (Get-QuotedSubstitutions -Part $part)) {
            Get-RunParts -Command $inside -Tool $Tool -Depth ($Depth + 1)
        }
        if ($script) { Get-RunParts -Command $script.Command -Tool $script.Tool -Depth ($Depth + 1) }
    }
}
