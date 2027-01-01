# Tests for .claude/hooks/guard-central.ps1. Runs in the CI (Windows) and locally through py scripts/dev.py pytests.
# This file is a protected "trava".

$ErrorActionPreference = 'Stop'
$hook = Join-Path $PSScriptRoot '..\..\.claude\hooks\guard-central.ps1'
. $hook

$central = 'C:/Estudos/Central de Teste'
$project = 'C:/Estudos/Nexum'
$failures = 0
$total = 0

function Assert-Decision {
    param([string] $Expected, [string] $Tool, [hashtable] $ToolInput)
    $script:total++
    $actual = (Get-CentralDecision -ToolName $Tool -ToolInput ([pscustomobject]$ToolInput) -CentralPath $central -WorkingDirectory $project).Decision
    if ($actual -ne $Expected) {
        Write-Output "FAIL: expected '$Expected' but got '$actual' for $Tool $($ToolInput | ConvertTo-Json -Compress)"
        $script:failures++
    }
}

# The specs, the findings, the lessons and the code of the OpenMU can be read.
Assert-Decision 'allow' 'Read' @{ file_path = "$central/docs/specs/arquitetura/a.md" }
Assert-Decision 'allow' 'Read' @{ file_path = "$central/docs/GLOSSARIO.md" }
Assert-Decision 'allow' 'Read' @{ file_path = "$central/knowledge/INDEX.md" }
Assert-Decision 'allow' 'Read' @{ file_path = "$central/licoes/INDEX.md" }
Assert-Decision 'allow' 'Read' @{ file_path = "$central/Server/src/Network/Packets/ClientToServer/ClientToServerPackets.xml" }
Assert-Decision 'allow' 'Read' @{ file_path = 'C:\Estudos\Central de Teste\knowledge\a.md' }
Assert-Decision 'allow' 'Read' @{ file_path = 'c:/estudos/central de teste/SERVER/docs/a.md' }
Assert-Decision 'allow' 'Read' @{ file_path = '/c/Estudos/Central de Teste/docs/specs/a.md' }
Assert-Decision 'allow' 'Read' @{ file_path = '../Central de Teste/knowledge/a.md' }
Assert-Decision 'allow' 'Grep' @{ pattern = 'walk'; path = "$central/knowledge" }
Assert-Decision 'allow' 'Grep' @{ pattern = 'C1 D4'; path = "$central/Server/docs/Packets" }
Assert-Decision 'allow' 'Glob' @{ pattern = '*.md'; path = "$central/docs/specs" }
Assert-Decision 'allow' 'Glob' @{ pattern = "$central/licoes/**/*.md" }

# The code of the MuMain is never read (clean room), in any form of the path.
Assert-Decision 'deny' 'Read' @{ file_path = "$central/Client/src/source/main.cpp" }
Assert-Decision 'deny' 'Read' @{ file_path = 'C:\Estudos\Central de Teste\Client\README.md' }
Assert-Decision 'deny' 'Read' @{ file_path = 'c:/estudos/central de teste/client/docs/adr/a.md' }
Assert-Decision 'deny' 'Read' @{ file_path = '/c/Estudos/Central de Teste/Client/a.cpp' }
Assert-Decision 'deny' 'Read' @{ file_path = "$central/knowledge/../Client/a.cpp" }
Assert-Decision 'deny' 'Read' @{ file_path = '../Central de Teste/Client/a.cpp' }
Assert-Decision 'deny' 'Grep' @{ pattern = 'x'; path = "$central/Client" }
Assert-Decision 'deny' 'Glob' @{ pattern = "$central/Client/**" }
Assert-Decision 'deny' 'Glob' @{ pattern = '../Client/**'; path = "$central/knowledge" }

# The rest of the knowledge center is blocked too.
Assert-Decision 'deny' 'Read' @{ file_path = "$central/graphify-out/graph.json" }
Assert-Decision 'deny' 'Read' @{ file_path = "$central/.claude/settings.json" }
Assert-Decision 'deny' 'Read' @{ file_path = "$central/CLAUDE.md" }
Assert-Decision 'deny' 'Read' @{ file_path = "$central/templates/a.md" }
Assert-Decision 'deny' 'Read' @{ file_path = "$central/knowledge-falso/a.md" }
Assert-Decision 'deny' 'Read' @{ file_path = "$central/clientes/a.md" }
Assert-Decision 'deny' 'Grep' @{ pattern = 'x'; path = $central }
Assert-Decision 'deny' 'Glob' @{ pattern = '**/*.cpp'; path = $central }

# Searches that would go through the knowledge center from above are blocked.
Assert-Decision 'deny' 'Grep' @{ pattern = 'x'; path = 'C:/Estudos' }
Assert-Decision 'deny' 'Grep' @{ pattern = 'x'; path = '..' }
Assert-Decision 'deny' 'Glob' @{ pattern = '**/*.cpp'; path = 'C:/Estudos' }
Assert-Decision 'deny' 'Glob' @{ pattern = 'Central de Teste/Client/**'; path = 'C:/Estudos' }

# Nothing is ever written there.
Assert-Decision 'deny' 'Write' @{ file_path = "$central/knowledge/novo.md" }
Assert-Decision 'deny' 'Edit' @{ file_path = "$central/docs/specs/a.md" }
Assert-Decision 'deny' 'Edit' @{ file_path = "$central/Server/src/a.cs" }
Assert-Decision 'deny' 'NotebookEdit' @{ notebook_path = "$central/licoes/a.ipynb" }

# The terminal cannot reach it.
Assert-Decision 'deny' 'Bash' @{ command = 'cat "C:/Estudos/Central de Teste/knowledge/a.md"' }
Assert-Decision 'deny' 'Bash' @{ command = 'cat "/c/Estudos/Central de Teste/Client/a.cpp"' }
Assert-Decision 'deny' 'Bash' @{ command = 'cd ../"Central de Teste" && ls' }
Assert-Decision 'deny' 'PowerShell' @{ command = 'Get-Content "C:\Estudos\Central de Teste\Client\a.cpp"' }
Assert-Decision 'deny' 'Bash' @{ command = 'grep -rn secret ..' }
Assert-Decision 'deny' 'Bash' @{ command = 'find ../.. -name "*.cpp"' }
Assert-Decision 'deny' 'Bash' @{ command = 'grep -r secret "C:/Estudos"' }
Assert-Decision 'deny' 'Bash' @{ command = 'rg secret /c/Estudos/' }
Assert-Decision 'deny' 'PowerShell' @{ command = 'Get-ChildItem -Recurse ..' }

# CA-03 of specs/0010-chao-em-3d/spec.md (P-0074): a command that reads the local file, which has the path, reaches it too.
$local = '.claude/central.local.json'
$readsOfTheFile = @(
    @('Bash', "cat $local"),
    @('Bash', "cat `"C:/Estudos/Nexum Novo/$local`""),
    @('Bash', 'cd .claude && cat central.local.json'),
    @('Bash', 'cat .claude/central*'),
    @('Bash', "jq -r .path < $local"),
    @('Bash', "git commit -m `"docs: say it`" && cat $local"),
    @('Bash', "git commit -F $local"),
    @('Bash', "for file in AGENTS.md $local; do cat `"`$file`"; done"),
    @('Bash', "git diff --no-index docs `"`$(jq -r .path `"$local`")/docs`""),
    @('Bash', "central=`$(py -c `"import json;print(json.load(open('$local'))['path'])`"); ls `"`$central/docs`""),
    @('Bash', "py - <<'EOF'`nimport json`nprint(json.load(open('$local')))`nEOF"),
    @('Bash', "bash -c 'cat $local'"),
    @('Bash', "grep path $local"),
    @('Bash', "grep -e path $local"),
    @('Bash', "grep -A 1 path $local"),
    @('Bash', 'rg path -g central.local.json .claude'),
    @('Bash', 'rg -g central.local.json path .claude'),
    @('Bash', "echo `"$local is here`"; cat $local"),
    @('PowerShell', "`$central = (Get-Content $local -Raw | ConvertFrom-Json).path; git diff --no-index docs/referencia `"`$central/docs/specs`""),
    @('PowerShell', "git diff --no-index docs `"`$((Get-Content $local | ConvertFrom-Json).path)/docs`""),
    @('PowerShell', "`$file = `"$local`"; Get-Content `$file"),
    @('PowerShell', 'Get-Content "$env:CLAUDE_PROJECT_DIR\.claude\central.local.json"'),
    @('PowerShell', "[IO.File]::ReadAllText('C:\Estudos\Nexum Novo\.claude\central.local.json')"),
    @('PowerShell', "'AGENTS.md','$local' | Get-Content"),
    @('PowerShell', "Get-Content 'my notes.md','$local'"),
    @('PowerShell', "Select-String -Path $local path"),
    @('PowerShell', "if (Test-Path $local) { Get-Content $local }"),
    @('PowerShell', "Select-String -Path $local -Pattern path"),
    @('PowerShell', "Select-String path $local"),
    @('PowerShell', "powershell -NoProfile -Command `"Get-Content $local`"")
)
foreach ($case in $readsOfTheFile) { Assert-Decision 'deny' $case[0] @{ command = $case[1] } }

# What only names the file passes: a message, a search, a sentence, a list in a here-document and the question whether it
# exists. The Read tool still reads it: the skills start there.
$namesOfTheFile = @(
    @('Bash', "git commit -m `"feat(0010): refuse a command that reads $local`""),
    @('Bash', "git commit -m '$local'"),
    @('Bash', "git commit -F - <<'EOF'`nfeat(0010): refuse it`n`n$local`nEOF"),
    @('Bash', "git commit -m `"`$(cat <<'EOF'`nfeat(0010): refuse `"$local`"`nEOF`n)`""),
    @('Bash', "gh pr create --title `"Fatia 10`" --body `"$local`""),
    @('Bash', "grep -rn `"$local`" docs"),
    @('Bash', "grep -rn -A 2 central.local.json docs"),
    @('Bash', "grep -rn -e central.local.json docs"),
    @('Bash', "grep -rn -e path -e central.local.json docs"),
    @('Bash', "LC_ALL=C grep -rn central.local.json docs"),
    @('Bash', "echo `"`$number: $local`""),
    @('PowerShell', "git commit -m `"docs: say ```"$local```" to it`""),
    @('Bash', "git grep -n central.local.json | cut -c1-200"),
    @('Bash', "git -C . log --oneline --grep central.local.json"),
    @('Bash', "git -C . grep -n central.local.json docs"),
    @('Bash', 'rg -n "central\.local" docs'),
    @('Bash', "echo `"$local stays out of Git`""),
    @('Bash', "echo `"the file $local`""),
    @('Bash', "git check-ignore -v $local"),
    @('Bash', "[ -f $local ] && echo yes"),
    @('Bash', "cat > notes.md <<'EOF'`n.claude/settings.local.json`n$local`nEOF"),
    @('Bash', "py - <<'EOF'`nprint('the file $local stays out of Git')`nEOF"),
    @('Bash', 'cat .claude/settings.local.json'),
    @('PowerShell', "git commit -m @'`nfeat(0010): refuse it`n`n$local`n'@"),
    @('PowerShell', "Select-String -Path docs\*.md -Pattern `"$local`""),
    @('PowerShell', "Select-String `"$local`" docs\*.md"),
    @('PowerShell', "Select-String docs\*.md -Pattern `"$local`""),
    @('PowerShell', "echo `"see ```" $local ```" there`""),
    @('PowerShell', "Test-Path $local")
)
foreach ($case in $namesOfTheFile) { Assert-Decision 'none' $case[0] @{ command = $case[1] } }
Assert-Decision 'none' 'Read' @{ file_path = $local }
Assert-Decision 'none' 'Read' @{ file_path = "$project/$local" }

# Normal work is not affected.
Assert-Decision 'none' 'Read' @{ file_path = "$project/docs/VISION.md" }
Assert-Decision 'none' 'Read' @{ file_path = 'docs/referencia/especificacao-engine-propria-caminho-b.md' }
Assert-Decision 'none' 'Write' @{ file_path = "$project/Engine/Core/Private/A.cpp" }
Assert-Decision 'none' 'Grep' @{ pattern = 'x'; path = "$project/Engine" }
Assert-Decision 'none' 'Grep' @{ pattern = 'x' }
Assert-Decision 'none' 'Glob' @{ pattern = 'Engine/**/*.cpp' }
Assert-Decision 'none' 'Bash' @{ command = 'py scripts/dev.py verify' }
Assert-Decision 'none' 'Bash' @{ command = 'grep -rn "CA-01" tests/' }
Assert-Decision 'none' 'Bash' @{ command = 'ls ..' }
Assert-Decision 'none' 'Bash' @{ command = 'cd .. && pwd' }
Assert-Decision 'none' 'Bash' @{ command = 'grep -r x "C:/Estudos/Nexum/Engine"' }

# The real script: what it prints and how it exits.
function Invoke-Hook {
    param([string] $ProjectDirectory, [string] $Json, [string] $Script = $hook)
    $start = New-Object System.Diagnostics.ProcessStartInfo
    $start.FileName = 'powershell'
    $start.Arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$Script`""
    $start.UseShellExecute = $false
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.EnvironmentVariables['CLAUDE_PROJECT_DIR'] = $ProjectDirectory
    $process = [System.Diagnostics.Process]::Start($start)
    $bytes = (New-Object System.Text.UTF8Encoding($false)).GetBytes($Json)
    $process.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
    $process.StandardInput.Close()
    $output = $process.StandardOutput.ReadToEnd()
    $errors = $process.StandardError.ReadToEnd()
    $process.WaitForExit()
    return @{ Code = $process.ExitCode; Output = $output; Errors = $errors }
}

function Assert-Hook {
    param([string] $Name, $Result, [int] $Code, [string] $Text)
    $script:total++
    if ($Result.Code -ne $Code -or -not ($Result.Output + $Result.Errors).Contains($Text)) {
        Write-Output "FAIL: $Name -> exit $($Result.Code), output '$($Result.Output)', errors '$($Result.Errors)'"
        $script:failures++
    }
}

$temporary = Join-Path ([System.IO.Path]::GetTempPath()) ([System.IO.Path]::GetRandomFileName())
New-Item -ItemType Directory -Path (Join-Path $temporary '.claude') | Out-Null
$configuration = Join-Path $temporary '.claude/central.local.json'
try {
    $read = '{"tool_name":"Read","cwd":"C:/Estudos/Nexum","tool_input":{"file_path":"C:/Estudos/Central de Teste/%s"}}'

    Assert-Hook 'no configuration' (Invoke-Hook $temporary ($read -replace '%s', 'Client/a.cpp')) 0 ''

    Set-Content -LiteralPath $configuration -Value '{"path":"C:/Estudos/Central de Teste"}' -Encoding UTF8
    Assert-Hook 'the code of the MuMain is blocked' (Invoke-Hook $temporary ($read -replace '%s', 'Client/a.cpp')) 2 'clean room'
    Assert-Hook 'findings are allowed' (Invoke-Hook $temporary ($read -replace '%s', 'knowledge/a.md')) 0 '"permissionDecision":"allow"'
    Assert-Hook 'specs are allowed' (Invoke-Hook $temporary ($read -replace '%s', 'docs/specs/a.md')) 0 '"permissionDecision":"allow"'
    Assert-Hook 'the rest is blocked' (Invoke-Hook $temporary ($read -replace '%s', 'graphify-out/a.json')) 2 'Only docs/'
    Assert-Hook 'unreadable request' (Invoke-Hook $temporary 'not json') 2 'blocked for safety'

    $run = '{"tool_name":"PowerShell","cwd":"C:/Estudos/Nexum","tool_input":{"command":"%s"}}'
    $reads = $run -replace '%s', "Get-Content $local"
    Assert-Hook 'the local file is blocked' (Invoke-Hook $temporary $reads) 2 'cannot be reached from the terminal. Use the Read'
    Assert-Hook 'the local file is for the Read tool' (Invoke-Hook $temporary $reads) 2 'is for the Read tool only'
    Assert-Hook 'a message with its name is allowed' (Invoke-Hook $temporary ($run -replace '%s', "git commit -m '$local'")) 0 ''
    $deep = "cat $local"
    foreach ($level in 1..10) { $deep = "echo `"`$($deep)`"" }
    $deep = @{ tool_name = 'Bash'; cwd = $project; tool_input = @{ command = $deep } } | ConvertTo-Json -Compress
    Assert-Hook 'too many commands inside one another' (Invoke-Hook $temporary $deep) 2 'could not be understood'
    $alone = Join-Path $temporary 'guard-central.ps1'
    Copy-Item -LiteralPath $hook -Destination $alone
    Assert-Hook 'a guard without command-text.ps1' (Invoke-Hook $temporary ($run -replace '%s', 'git status') $alone) 2 'command-text.ps1 could not be loaded'

    Set-Content -LiteralPath $configuration -Value 'not json' -Encoding UTF8
    Assert-Hook 'invalid configuration' (Invoke-Hook $temporary ($read -replace '%s', 'knowledge/a.md')) 2 'central.local.json is invalid'
}
finally {
    Remove-Item -LiteralPath $temporary -Recurse -Force
}

Write-Output "guard-central tests: $($total - $failures) of $total passed."
if ($failures -gt 0) { exit 1 }
exit 0
