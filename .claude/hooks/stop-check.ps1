# Claude Code Stop hook: before the agent finishes a turn, runs the documentation and red-line checks on the changes of
# this session that are not committed (and the build, if one of them is code). Exit code 2 sends the problems back to the
# agent, which must fix them before finishing. This file is a protected "trava". Tests: tests/hooks/stop-check.tests.ps1.
#
# Several sessions work in this folder (/orquestrar), and each one answers only for its own changes (P-0075). The history
# that Claude Code keeps of the session says which files it edited, and when each of its commands ran. A file is of the
# session when it edited the file, or when the file changed for the last time while one of its commands was running.
# Whatever the hook cannot tell, such as with a history that it cannot read, counts as a change of the session.

# The tools that change no file of the project. One that is not here, such as a new one, may change any of them from its
# call on. The changes of an agent are in a history of its own.
$HarmlessTools = '^(Read|Grep|Glob|WebFetch|WebSearch|ToolSearch|Skill|Agent|Task|AskUserQuestion|SendMessage|SendUserFile|' +
    'ListAgents|TaskStop|ScheduleWakeup|MarkChapter|EnterPlanMode|ExitPlanMode|mcp__ccd_\w+|mcp__Claude_Browser__\w+|' +
    'mcp__terminal__(read_terminal|list_terminal_tabs))$'
$CopyingCommand = '\b(cp|mv|copy\w*|move|xcopy|robocopy|rsync|tar|unzip|7z)\b|(Copy|Move)-Item|Expand-Archive'
$Never = [datetime]::MaxValue

# When a line of a history was written: the last time in it.
function Get-LineTime([string] $Line) {
    $times = @([regex]::Matches($Line, '"timestamp":"(\d{4}-\d\d-\d\dT[\d:.]+Z)"') |
            ForEach-Object { ([datetime]$_.Groups[1].Value).ToUniversalTime() } | Sort-Object)
    if ($times.Count -eq 0) { throw 'The history has a call without a time.' }
    return $times[-1]
}

# Whether a command can leave a program running after it ends. In Bash, a wait after the last & waits for all of them.
function Test-LeavesProgram([string] $Command, [string] $Tool) {
    $bare = $Command -replace '''[^'']*''|"[^"]*"', '_'
    if ($Tool -eq 'PowerShell') { return $bare -match '\bStart-(Process|Job|ThreadJob)\b|[^&]&\s*$' }
    return $bare -match '(^|[^&>])&(?![&>\d])(?![\s\S]*[\s;]wait\s*($|[;\n]))|\b(nohup|setsid|disown)\b'
}

# The files that a session edited, when each call that may write ran, and how many agents it called. A history that is
# not as the hook knows it is refused: a broken line, or the result of a call that is not there.
function Read-History([string] $Path) {
    $calls = @{}
    $ends = @{}
    $noticed = @{}
    # Claude Code may be writing to it now.
    $reader = New-Object System.IO.StreamReader((New-Object System.IO.FileStream($Path, 'Open', 'Read', 'ReadWrite, Delete')))
    try {
        $known = $false
        while ($null -ne ($line = $reader.ReadLine())) {
            if ($line.Length -eq 0) { continue }
            if ($line[0] -ne '{' -or $line[-1] -ne '}') { throw 'The history has a broken line.' }
            if ($line.Contains('"type":"assistant"')) {
                $known = $true
                if (-not $line.Contains('"type":"tool_use"')) { continue }
                $time = Get-LineTime $line
                foreach ($item in ($line | ConvertFrom-Json).message.content) {
                    if ($item.type -eq 'tool_use') {
                        $calls[[string]$item.id] = @{ Tool = [string]$item.name; Input = $item.input; Start = $time }
                    }
                }
            }
            elseif ($line.Contains('"type":"user"') -and $line.Contains('"type":"tool_result"')) {
                # A command in the background goes on after its answer, until the notice below.
                $time = if ($line.Contains('"backgroundTaskId":"')) { $Never } else { Get-LineTime $line }
                # The answer of a search has other ids inside it, which are of no call here.
                $results = @([regex]::Matches($line, '"tool_use_id":"([^"]+)"') | ForEach-Object { $_.Groups[1].Value } |
                        Where-Object { $calls.ContainsKey($_) })
                if ($results.Count -eq 0) { throw 'The history has a result without its call.' }
                foreach ($id in $results) { $ends[$id] = $time }
            }
            elseif ($line.StartsWith('{"type":"queue-operation","operation":"enqueue"') -and $line -match '<status>(completed|failed|killed)</status>') {
                $time = Get-LineTime $line
                foreach ($match in [regex]::Matches($line, '<tool-use-id>([^<]+)</tool-use-id>')) { $noticed[$match.Groups[1].Value] = $time }
            }
        }
    }
    finally {
        $reader.Dispose()
    }
    if (-not $known) { throw 'The history has no answer of the agent.' }

    $history = @{ Edited = @(); Calls = @(); Agents = 0 }
    foreach ($id in $calls.Keys) {
        $call = $calls[$id]
        if ($call.Tool -match '^(Agent|Task)$') { $history.Agents++ }
        if ($call.Tool -match $HarmlessTools) { continue }
        # Two seconds of margin, between the clock of the history and the one of the files.
        $start = $call.Start.AddSeconds(-2)
        $end = if (-not $ends.ContainsKey($id)) { $Never } elseif ($noticed.ContainsKey($id)) { $noticed[$id] } else { $ends[$id] }
        if ($call.Tool -match '^(Edit|Write|MultiEdit|NotebookEdit)$') {
            $file = [string]$(if ($call.Input.file_path) { $call.Input.file_path } else { $call.Input.notebook_path })
            if (-not $file) { throw 'The history has an edit without a file.' }
            $history.Edited += '/' + $file.Replace('\', '/')
        }
        elseif ($call.Tool -match '^(Bash|PowerShell)$') {
            $command = [string]$call.Input.command
            if (Test-LeavesProgram $command $call.Tool) { $end = $Never }
            # A copy can keep the time of the original, which may be any time before it.
            if ($command -match $CopyingCommand) { $start = [datetime]::MinValue }
        }
        else {
            $end = $Never
        }
        $history.Calls += @{ Start = $start; End = $(if ($end -eq $Never) { $end } else { $end.AddSeconds(2) }) }
    }
    return $history
}

# Whether a file, or a folder that it is in, was made or changed while one of these calls was running. The files of a
# folder that was moved here keep their times, and only the folder above them has a new one.
function Test-ChangedDuring([string] $Path, [object[]] $Calls) {
    if ($Calls.Count -eq 0) { return $false }
    # Nothing says when a file was deleted, so any call may have done it.
    if (-not (Test-Path -LiteralPath $Path)) { return $true }
    for (; $Path; $Path = Split-Path $Path) {
        $item = Get-Item -LiteralPath $Path -Force
        foreach ($time in @($item.LastWriteTimeUtc, $item.CreationTimeUtc)) {
            foreach ($call in $Calls) {
                if ($call.Start -le $time -and $time -le $call.End) { return $true }
            }
        }
    }
    return $false
}

# The changed files that are of the session with this history.
function Get-OwnChanges([string[]] $Changed, [string] $Transcript) {
    try {
        $ErrorActionPreference = 'Stop'
        $histories = @(Read-History $Transcript)
        $folder = ($Transcript -replace '\.jsonl$', '') + '/subagents'
        if (Test-Path -LiteralPath $folder) {
            $histories += @(Get-ChildItem -LiteralPath $folder -Recurse -Filter '*.jsonl' | ForEach-Object { Read-History $_.FullName })
        }
        $agents = ($histories | ForEach-Object { $_.Agents } | Measure-Object -Sum).Sum
        if ($histories.Count - 1 -lt $agents) { throw 'The history of an agent is missing.' }
        $edited = @($histories | ForEach-Object { $_.Edited })
        $calls = @($histories | ForEach-Object { $_.Calls })
        return @($Changed | Where-Object {
                $path = $_
                @($edited | Where-Object { $_.EndsWith("/$path", [StringComparison]::OrdinalIgnoreCase) }).Count -gt 0 -or
                (Test-ChangedDuring $path $calls)
            })
    }
    catch {
        return $Changed
    }
}

function Invoke-Python {
    param([string[]] $Arguments)
    if (Get-Command py -ErrorAction SilentlyContinue) {
        & py -3 @Arguments 2>&1
    }
    else {
        & python3 @Arguments 2>&1
    }
}

if ($MyInvocation.InvocationName -ne '.') {
    [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false)
    if ($env:CLAUDE_PROJECT_DIR) { Set-Location -LiteralPath $env:CLAUDE_PROJECT_DIR }

    try {
        # In UTF-8, whatever the code page of the console: the path of the history can have accents.
        $payload = (New-Object System.IO.StreamReader([Console]::OpenStandardInput())).ReadToEnd() | ConvertFrom-Json
    }
    catch {
        $payload = $null
    }

    # Avoid an endless loop: when this hook already sent the agent back once, let it stop.
    if ($payload -and $payload.stop_hook_active) { exit 0 }

    # Each file by itself, also inside a new folder. Without the optional lock, a git add of another session never fails.
    $listed = @(git --no-optional-locks status --porcelain -z --no-renames --untracked-files=all -- Engine Kit Games Tools tests scripts docs specs templates cmake .claude AGENTS.md CLAUDE.md CMakeLists.txt 2>$null) -join "`n"
    $changed = @($listed -split "`0" | Where-Object { $_.Length -gt 3 } | ForEach-Object { $_.Substring(3) })
    if ($changed.Count -gt 0) { $changed = @(Get-OwnChanges $changed ([string]$payload.transcript_path)) }
    if ($changed.Count -eq 0) { exit 0 }

    $problems = @()

    $checks = Invoke-Python @('scripts/checks/run.py', 'docs', 'terms')
    if ($LASTEXITCODE -ne 0) {
        $problems += 'Documentation and red-line checks failed:'
        $problems += @($checks | ForEach-Object { "  $_" })
    }

    if (@($changed | Where-Object { $_ -match '(\.(cpp|hpp|cmake)|CMakeLists\.txt)$' }).Count -gt 0) {
        $build = @(Invoke-Python @('scripts/dev.py', 'build') | ForEach-Object { "$_" })
        if ($LASTEXITCODE -ne 0) {
            $problems += 'Build failed:'
            $reasons = @($build | Where-Object { $_ -match '\berror\b' -and $_ -notmatch 'system_error' } | Select-Object -Unique -First 20)
            # Without an error of the compiler, dev.py itself refused, such as while another command uses the folder.
            if ($reasons.Count -eq 0) { $reasons = @($build | Where-Object { $_ } | Select-Object -Last 10) }
            $problems += @($reasons | ForEach-Object { "  $_" })
        }
    }

    if ($problems.Count -gt 0) {
        # Without this line, Claude Code takes a "No such file" of the compiler for a hook that did not even start.
        Write-Output 'stop-check.ps1 found problems.'
        [Console]::Error.WriteLine("stop-check.ps1: fix these problems before finishing (or explain to the owner why you cannot):`n" + ($problems -join "`n"))
        exit 2
    }

    exit 0
}
