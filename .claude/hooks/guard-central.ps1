# Claude Code PreToolUse hook for the tools that read files, write files or run commands.
# Applies the access rules of the knowledge center (docs/adr/0027-central-de-conhecimento-e-sala-limpa.md):
#   docs/, knowledge/, licoes/ and Server/ (OpenMU, MIT)   reading is allowed
#   Client/ (MuMain)                                         always blocked: the Nexum is written in a clean room
#   the rest                                                 blocked, including from the terminal
#   writing                                                  always blocked
# The location of the knowledge center comes from .claude/central.local.json, which stays out of Git.
# Tests: tests/hooks/guard-central.tests.ps1. This file is a protected "trava".

try { . (Join-Path $PSScriptRoot 'command-text.ps1') }
catch {
    [Console]::Error.WriteLine('Blocked by guard-central.ps1: command-text.ps1 could not be loaded, so the request was blocked for safety.')
    exit 2
}

# The parts of the knowledge center that the Nexum may read, in lower case (paths are compared in lower case).
$script:ReadableParts = @('docs', 'knowledge', 'licoes', 'server')
$script:CleanRoomPart = 'client'

function ConvertTo-NormalPath {
    param([string] $Path, [string] $BaseDirectory = '')

    $value = ($Path.Trim().Trim('"', "'")) -replace '\\', '/'
    if ($value -match '^/([a-zA-Z])(/.*)?$') {
        $value = $Matches[1] + ':' + $Matches[2]
    }
    $isRooted = ($value -match '^[a-zA-Z]:(/|$)') -or $value.StartsWith('/')
    if (-not $isRooted -and $BaseDirectory) {
        $value = (ConvertTo-NormalPath -Path $BaseDirectory) + '/' + $value
    }

    $parts = New-Object System.Collections.Generic.List[string]
    foreach ($part in ($value -split '/')) {
        if ($part -eq '' -or $part -eq '.') { continue }
        if ($part -eq '..') {
            if ($parts.Count -gt 1) { $parts.RemoveAt($parts.Count - 1) }
            continue
        }
        $parts.Add($part)
    }
    return ($parts -join '/').ToLowerInvariant()
}

# The part of a search pattern before the first wildcard.
function Get-PathBeforeWildcard {
    param([string] $Pattern)

    $normal = $Pattern -replace '\\', '/'
    $wildcard = $normal.IndexOfAny([char[]]'*?[{')
    if ($wildcard -lt 0) { return $normal }
    $prefix = $normal.Substring(0, $wildcard)
    $slash = $prefix.LastIndexOf('/')
    if ($slash -lt 0) { return '' }
    return $prefix.Substring(0, $slash)
}

function New-Decision {
    param([string] $Decision, [string] $Reason = '')
    return @{ Decision = $Decision; Reason = $Reason }
}

function Test-InsidePart {
    param([string] $Inside, [string] $Part)
    return ($Inside -eq $Part -or $Inside.StartsWith("$Part/"))
}

# What the rules say about one path. $Central and $Target are already normalized.
function Get-PathDecision {
    param([string] $Target, [string] $Central, [bool] $IsWrite, [bool] $IsSearch)

    if ($Target -eq $Central -or $Target.StartsWith("$Central/")) {
        $inside = $Target.Substring($Central.Length).TrimStart('/')
        if ($IsWrite) {
            return New-Decision 'deny' 'Nothing is ever written in the knowledge center.'
        }
        if (Test-InsidePart -Inside $inside -Part $script:CleanRoomPart) {
            return New-Decision 'deny' 'The code of the MuMain is never read: the Nexum is written in a clean room, from the specs and findings of the knowledge center. Use /consultar-central.'
        }
        foreach ($part in $script:ReadableParts) {
            if (Test-InsidePart -Inside $inside -Part $part) {
                return New-Decision 'allow' 'The specs, findings and lessons of the knowledge center, and the code of the OpenMU (MIT), can be read.'
            }
        }
        if ($IsSearch -and $inside -eq '') {
            return New-Decision 'deny' 'This search would also go through the code of the MuMain. Search docs/, knowledge/, licoes/ or Server/ of the knowledge center.'
        }
        return New-Decision 'deny' 'Only docs/, knowledge/, licoes/ and Server/ of the knowledge center can be read. Use /consultar-central.'
    }
    if ($IsSearch -and $Central.StartsWith("$Target/")) {
        return New-Decision 'deny' 'This search would also go through the knowledge center. Search a narrower folder.'
    }
    return New-Decision 'none'
}

# The local file with the path of the knowledge center, also with a wildcard in its name.
$script:LocalFile = '(?:central\.local\.json|\.claude[\\/]+central[\w.]*[*?\[])'

# True for the path of the local file. A sentence that names the file is no path: it has spaces, and the only spaces of a
# path are in the names of its folders.
function Test-LocalFilePath([string] $Text) {
    $folderWithSpace = '(?:[a-z]:[\\/]|[\\/.~$%])[^\n]*\s(?!\.claude|central)\S*'
    return $Text.Trim() -match ('^(?:\S*|' + $folderWithSpace + ')' + $script:LocalFile + '\S*$')
}

# The words of a command that are only text for it: what a search looks for, and the message of a commit or of a pull
# request. Returns their positions.
function Get-TextPositions([string[]] $Values) {
    $name = $Values[0] -replace '^.*[/\\]', '' -replace '\.exe$', ''
    $start = 1
    $options = ''
    $withValue = ''
    if ($name -eq 'git') {
        while ($start -lt $Values.Count -and $Values[$start] -match '^-') { $start += $(if ($Values[$start] -cmatch '^-[cC]$') { 2 } else { 1 }) }
        if ($start -ge $Values.Count) { return }
        $name = $Values[$start]
        $start++
        if ($name -ne 'grep') { $options = '^(?:-[a-z]*m|--message|--grep|-S|-G)$' }
    }
    elseif ($name -eq 'gh') { $options = '^(?:-t|--title|-b|--body)$' }
    if ($name -match '^(?:[ef]?grep|rg)$') {
        $options = '^(?:-e|--regexp)$'
        $withValue = '^(?:-[ABCmgtTdD]|--(?:glob|type|include|exclude|exclude-dir|max-count|context|after-context|before-context))$'
    }
    elseif ($name -match '^(?:Select-String|sls)$') {
        $options = '^-Pattern$'
        $withValue = '^-(?:Path|LiteralPath|Include|Exclude|Context|Encoding|InputObject)$'
    }
    elseif (-not $options) { return }

    $positions = @()
    $first = -1
    for ($index = $start; $index -lt $Values.Count; $index++) {
        if ($Values[$index] -cmatch $options) { $index++; $positions += $index }
        elseif ($withValue -and $Values[$index] -cmatch $withValue) { $index++ }
        elseif ($first -lt 0 -and $Values[$index] -notmatch '^-') { $first = $index }
    }
    # Without the option, a search looks for its first word.
    if ($withValue -and $positions.Count -eq 0 -and $first -ge 0) { return $first }
    return $positions
}

# P-0074: a command that reads the local file can reach the knowledge center without writing its path. The name of the
# file inside a message, a search or a sentence passes, and so does asking whether the file exists.
function Test-ReadsLocalFile {
    param([string] $Command, [string] $Tool)

    if ($Command -notmatch $script:LocalFile) { return $false }
    foreach ($part in (Get-RunParts -Command $Command -Tool $Tool)) {
        $text = $part.Text -replace $script:BeforeProgram, ''
        if ($text -match '^(?:Test-Path|test|\[\[?|git\s+check-ignore)(?=\s)') { continue }

        $words = @(Get-CommandWords -Text $part.Text -Tool $part.Tool)
        # An assignment or an "if" before the program is read too, so the positions come from the words without them.
        $skipped = $words.Count - @(Get-CommandWords -Text $text -Tool $part.Tool).Count
        $values = @($words | ForEach-Object { Get-WordValue -Word $_ -Tool $part.Tool })
        $onlyText = @()
        if ($skipped -lt $values.Count) {
            $onlyText = @(Get-TextPositions ([string[]]$values[$skipped..($values.Count - 1)]) | ForEach-Object { $_ + $skipped })
        }
        # The program of another language, given in the line or in a here-document, opens the file by a text of its own.
        $isProgram = @($values | Where-Object { $_ -match '(?:^|[/\\])(?:py|python[\d.]*|node|perl|ruby)(?:\.exe)?$' }).Count -gt 0

        for ($index = 0; $index -lt $words.Count; $index++) {
            if ($onlyText -contains $index) { continue }
            $texts = @($values[$index]) + @([regex]::Matches($words[$index], '"[^"]*"|''[^'']*''') |
                    ForEach-Object { Get-WordValue -Word $_.Value -Tool $part.Tool })
            if ($isProgram) {
                $texts += @([regex]::Matches($values[$index], '"[^"\n]*"|''[^''\n]*''') | ForEach-Object { $_.Value.Trim('"', "'") })
            }
            foreach ($candidate in $texts) {
                if (Test-LocalFilePath $candidate) { return $true }
            }
        }
    }
    return $false
}

function Get-CommandDecision {
    param([string] $Command, [string] $Central, [string] $Tool = 'Bash')

    $text = ($Command -replace '\\', '/').ToLowerInvariant()
    $leaf = $Central.Substring($Central.LastIndexOf('/') + 1)
    $refusal = 'The knowledge center cannot be reached from the terminal. Use the Read and Grep tools, or /consultar-central.'
    if ($text.Contains($leaf)) {
        return New-Decision 'deny' $refusal
    }
    if (Test-ReadsLocalFile -Command $Command -Tool $Tool) {
        return New-Decision 'deny' "$refusal The file with its path, .claude/central.local.json, is for the Read tool only."
    }

    $recursive = '(\bgrep\b[^;&|]*\s-[a-z]*r|\brg\b|\bfind\b|\btree\b|\bls\b[^;&|]*\s-[a-z]*r|\bget-childitem\b[^;&|]*-recurse|\bgci\b[^;&|]*-recurse|\bdir\b[^;&|]*-recurse)'
    if ($text -notmatch $recursive) {
        return New-Decision 'none'
    }
    $broad = 'A recursive search from this folder would also go through the knowledge center. Search a narrower folder.'
    if ($text -match '(^|[\s"''=])\.\.(/\.\.)*/?($|[\s"''|;&])') {
        return New-Decision 'deny' $broad
    }
    $ancestor = $Central
    while ($ancestor.Contains('/')) {
        $ancestor = $ancestor.Substring(0, $ancestor.LastIndexOf('/'))
        $bashForm = '/' + ($ancestor -replace ':', '')
        foreach ($form in @($ancestor, $bashForm)) {
            if ($text -match ('(^|[\s"''=])' + [regex]::Escape($form) + '/?($|[\s"''|;&])')) {
                return New-Decision 'deny' $broad
            }
        }
    }
    return New-Decision 'none'
}

function Get-CentralDecision {
    param(
        [string] $ToolName,
        $ToolInput,
        [string] $CentralPath,
        [string] $WorkingDirectory = ''
    )

    $central = ConvertTo-NormalPath -Path $CentralPath

    if ($ToolName -eq 'Bash' -or $ToolName -eq 'PowerShell') {
        return Get-CommandDecision -Command ([string]$ToolInput.command) -Central $central -Tool $ToolName
    }

    $isWrite = @('Edit', 'Write', 'MultiEdit', 'NotebookEdit') -contains $ToolName
    $isSearch = @('Grep', 'Glob') -contains $ToolName
    $targets = New-Object System.Collections.Generic.List[string]

    if ($isSearch) {
        $root = [string]$ToolInput.path
        if ([string]::IsNullOrWhiteSpace($root)) { $root = $WorkingDirectory }
        if ($ToolName -eq 'Glob' -and $ToolInput.pattern) {
            $beforeWildcard = Get-PathBeforeWildcard -Pattern ([string]$ToolInput.pattern)
            $targets.Add((ConvertTo-NormalPath -Path $beforeWildcard -BaseDirectory $root))
        }
        else {
            $targets.Add((ConvertTo-NormalPath -Path $root -BaseDirectory $WorkingDirectory))
        }
    }
    else {
        foreach ($name in @('file_path', 'notebook_path')) {
            $value = [string]$ToolInput.$name
            if (-not [string]::IsNullOrWhiteSpace($value)) {
                $targets.Add((ConvertTo-NormalPath -Path $value -BaseDirectory $WorkingDirectory))
            }
        }
    }

    $result = New-Decision 'none'
    foreach ($target in $targets) {
        $decision = Get-PathDecision -Target $target -Central $central -IsWrite $isWrite -IsSearch $isSearch
        if ($decision.Decision -eq 'deny') { return $decision }
        if ($decision.Decision -ne 'none') { $result = $decision }
    }
    return $result
}

if ($MyInvocation.InvocationName -ne '.') {
    [Console]::InputEncoding = New-Object System.Text.UTF8Encoding($false)
    [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false)

    function Stop-WithBlock([string] $Reason) {
        [Console]::Error.WriteLine("Blocked by .claude/hooks/guard-central.ps1: $Reason")
        exit 2
    }

    try {
        $payload = [Console]::In.ReadToEnd().TrimStart([char]0xFEFF) | ConvertFrom-Json
    }
    catch {
        Stop-WithBlock 'the request could not be read, so it was blocked for safety.'
    }

    $projectDirectory = if ($env:CLAUDE_PROJECT_DIR) { $env:CLAUDE_PROJECT_DIR } else { [string]$payload.cwd }
    $configuration = Join-Path $projectDirectory '.claude/central.local.json'
    if (-not (Test-Path -LiteralPath $configuration)) {
        exit 0
    }

    try {
        $centralPath = [string](Get-Content -LiteralPath $configuration -Raw -Encoding UTF8 | ConvertFrom-Json).path
    }
    catch {
        $centralPath = ''
    }
    if ([string]::IsNullOrWhiteSpace($centralPath)) {
        Stop-WithBlock '.claude/central.local.json is invalid: it needs a "path" field. Ask the owner to fix it.'
    }

    try {
        $decision = Get-CentralDecision -ToolName ([string]$payload.tool_name) -ToolInput $payload.tool_input `
            -CentralPath $centralPath -WorkingDirectory ([string]$payload.cwd)
    }
    catch {
        Stop-WithBlock "the request could not be understood, so it was blocked for safety: $($_.Exception.Message)"
    }

    switch ($decision.Decision) {
        'deny' { Stop-WithBlock $decision.Reason }
        'allow' {
            $answer = @{ hookSpecificOutput = @{
                    hookEventName            = 'PreToolUse'
                    permissionDecision       = $decision.Decision
                    permissionDecisionReason = $decision.Reason
                } }
            [Console]::Out.WriteLine(($answer | ConvertTo-Json -Compress -Depth 4))
        }
    }
    exit 0
}
