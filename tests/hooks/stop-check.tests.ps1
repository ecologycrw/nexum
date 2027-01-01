# Tests for .claude/hooks/stop-check.ps1: what it runs at the end of the turn of each session (P-0075, CA-02 of slice 10).
# The tag of the criterion is in scripts/checks/tests/test_dev.py. Runs locally through py scripts/dev.py pytests.
# This file is a protected "trava".

$ErrorActionPreference = 'Stop'
$hook = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\.claude\hooks\stop-check.ps1'))
. $hook

$script:failures = 0
$script:total = 0

function Assert-Same([string] $Name, [string[]] $Expected, [string[]] $Actual) {
    $script:total++
    $wanted = $Expected -join "`n"
    $found = $Actual -join "`n"
    if ($wanted -cne $found) {
        Write-Output "FAIL ($Name):`n  expected: $wanted`n  found:    $found"
        $script:failures++
    }
}

$utf8 = New-Object System.Text.UTF8Encoding($false)
$root = Join-Path ([IO.Path]::GetTempPath()) ('nexum-stop-check-' + [guid]::NewGuid().ToString('N'))
$outside = Join-Path $root 'outside'
$project = Join-Path $root 'The Nexum'

function Write-Text([string] $Path, [string] $Text) {
    $null = New-Item -ItemType Directory -Force -Path (Split-Path $Path)
    [IO.File]::WriteAllText($Path, $Text, $utf8)
}

# A history as Claude Code writes it. Each call has the seconds, from the start of these tests, when it starts and ends;
# without an end, it is in the background, and Notice says when it ended. The files are made in the first seconds, or in
# the first minutes of a busy computer.
$now = [datetime]::UtcNow
$script:number = 0
function New-History([object[]] $Calls, [string] $More = '', [string] $Path = '') {
    if (-not $Path) { $script:number++; $Path = Join-Path $root "históricos\$($script:number).jsonl" }
    $time = { param($seconds) $now.AddSeconds($seconds).ToString("yyyy-MM-dd'T'HH:mm:ss.fff'Z'", [Globalization.CultureInfo]::InvariantCulture) }
    $lines = @('{"type":"user","message":{"role":"user","content":"Go on."},"timestamp":"' + (& $time -9000) + '"}',
        '{"type":"assistant","message":{"content":[{"type":"text","text":"Yes."}]},"timestamp":"' + (& $time -8999) + '"}')
    $count = 0
    foreach ($call in $Calls) {
        $count++
        $given = ConvertTo-Json -Compress $call.Input
        $lines += '{"type":"assistant","message":{"content":[{"type":"tool_use","id":"toolu_' + $count + '","name":"' + $call.Tool + '","input":' + $given + '}]},"timestamp":"' + (& $time $call.Start) + '"}'
        $background = if ($null -eq $call.End) { ',"toolUseResult":{"backgroundTaskId":"b1"}' } else { '' }
        $end = if ($null -eq $call.End) { $call.Start } else { $call.End }
        $id = '"tool_use_id":"toolu_' + $count + '"'
        # Both ways that Claude Code writes a result, and the id of something else, which comes with the one of a search.
        $result = if ($count % 2) { $id + ',"type":"tool_result","content":"ok"' } else { '"type":"tool_result","content":[{"tool_use_id":"srvtoolu_1"}],' + $id }
        $lines += '{"type":"user","message":{"content":[{' + $result + '}]}' + $background + ',"timestamp":"' + (& $time $end) + '"}'
        if ($null -ne $call.Notice) {
            $lines += '{"type":"queue-operation","operation":"enqueue","timestamp":"' + (& $time $call.Notice) + '","content":"<task-notification>\n<tool-use-id>toolu_' + $count + '</tool-use-id>\n<status>completed</status>\n</task-notification>"}'
        }
    }
    Write-Text $Path (($lines -join "`n") + "`n" + $More)
    return $Path
}

function New-Edit([string] $File) { return @{ Tool = 'Edit'; Input = @{ file_path = $File }; Start = -100; End = -99 } }
function New-Command([string] $Command, $Start, $End, $Notice = $null, [string] $Tool = 'Bash') {
    return @{ Tool = $Tool; Input = @{ command = $Command }; Start = $Start; End = $End; Notice = $Notice }
}

# The scripts of this project only write down that they ran, and one of them fails when the case asks for it.
$script = @'
import os
import pathlib
import sys

name = pathlib.Path(__file__).name
with open(os.environ["STOP_CHECK_RAN"], "a", encoding="utf-8") as ran:
    print(name, *sys.argv[1:], file=ran)
if os.environ["STOP_CHECK_FAILS"] == name:
    print(os.environ["STOP_CHECK_SAYS"])
    sys.exit(1)
'@

# Starts the whole hook as Claude Code does, in a process of its own. The cases run at the same time.
function Start-StopCheck([string] $Payload, [string] $Fails = '', [string] $Says = '') {
    $script:number++
    $ran = Join-Path $root "ran-$($script:number).txt"
    $start = New-Object System.Diagnostics.ProcessStartInfo('powershell', "-NoProfile -ExecutionPolicy Bypass -File `"$hook`"")
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.EnvironmentVariables['CLAUDE_PROJECT_DIR'] = $project
    $start.EnvironmentVariables['STOP_CHECK_RAN'] = $ran
    $start.EnvironmentVariables['STOP_CHECK_FAILS'] = $Fails
    $start.EnvironmentVariables['STOP_CHECK_SAYS'] = $Says
    $process = [System.Diagnostics.Process]::Start($start)
    $bytes = $utf8.GetBytes($Payload)
    $process.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
    $process.StandardInput.Close()
    return @{ Process = $process; Ran = $ran; Output = $process.StandardOutput.ReadToEndAsync(); Errors = $process.StandardError.ReadToEndAsync() }
}

# The end of a hook that was started: its exit code, what it says in each output and what it ran.
function Wait-StopCheck([hashtable] $Hook) {
    $Hook.Process.WaitForExit()
    $said = @(($Hook.Output.Result + $Hook.Errors.Result) -split "`r?`n" | ForEach-Object { $_.TrimEnd() } | Where-Object { $_ })
    $ran = @(if (Test-Path -LiteralPath $Hook.Ran) { Get-Content -LiteralPath $Hook.Ran })
    return @("exit $($Hook.Process.ExitCode)") + $said + $ran
}

function New-Payload([string] $Transcript, [bool] $Active = $false) {
    return ConvertTo-Json -Compress @{ session_id = 'a'; transcript_path = $Transcript; stop_hook_active = $Active; hook_event_name = 'Stop' }
}

try {
    # What is copied and moved to the project later.
    Write-Text (Join-Path $outside 'Moved\Moved.cpp') 'int moved;'
    Write-Text (Join-Path $outside 'Copied.cpp') 'int copied;'
    [IO.File]::SetLastWriteTimeUtc((Join-Path $outside 'Copied.cpp'), $now.AddDays(-1))

    Write-Text (Join-Path $project '.gitignore') "/build/`n/scripts/`n"
    Write-Text (Join-Path $project 'build\readme.txt') ''
    Write-Text (Join-Path $project 'scripts\dev.py') $script
    Write-Text (Join-Path $project 'scripts\checks\run.py') $script
    Write-Text (Join-Path $project 'Engine\New Folder\Small.cpp') 'int small;'
    Write-Text (Join-Path $project 'docs\Ação.md') 'text'
    $null = git init --quiet $project
    $code = Join-Path $project 'Engine\New Folder\Small.cpp'
    $page = Join-Path $project 'docs\Ação.md'
    $checks = 'run.py docs terms'
    $build = 'dev.py build'

    # What the hook runs, and what the agent gets back. With an empty output, Claude Code would let a turn end when the
    # reason has "No such file".
    $before = New-Command 'git status' -3600 -3590
    $mine = New-Payload (New-History @((New-Edit $code)))
    $found = 'exit 2', 'stop-check.ps1 found problems.', 'stop-check.ps1: fix these problems before finishing (or explain to the owner why you cannot):'
    $use = 'The build folder is in use: dev.py verify, process 7, since 10:00:00.'
    $cases = @(
            @{ Name = 'the session that edited the code'; Ran = $checks, $build; Payload = New-Payload (New-History @($before, (New-Edit $code))) }
            @{ Name = 'a session that edited nothing, while another one changes the code'; Ran = @(); Payload = New-Payload (New-History @($before)) }
            @{ Name = 'a session that edited only a page'; Ran = @($checks); Payload = New-Payload (New-History @($before, (New-Edit $page))) }
            @{ Name = 'a command that was running when the code changed'; Ran = $checks, $build; Payload = New-Payload (New-History @((New-Command 'sed -i s/a/b/ *' -60 600))) }
            @{ Name = 'a history with a broken line'; Ran = $checks, $build; Payload = New-Payload (New-History @($before) "`0`0`0") }
            @{ Name = 'an input without a history'; Ran = $checks, $build; Payload = '{"stop_hook_active":false}' }
            @{ Name = 'an input that is not JSON'; Ran = $checks, $build; Payload = 'nothing' }
            @{ Name = 'the second end of the same turn'; Ran = @(); Payload = New-Payload (New-History @((New-Edit $code))) $true }
            @{ Name = 'an error of the compiler'; Ran = $checks, $build; Payload = $mine; Fails = 'dev.py'
                Says = "[1/2] Building`nSmall.cpp(1): fatal error C1083: No such file or directory`nFAILED: build"
                Answer = $found + 'Build failed:' + '  Small.cpp(1): fatal error C1083: No such file or directory' }
            @{ Name = 'a refusal of dev.py'; Ran = $checks, $build; Payload = $mine; Fails = 'dev.py'; Says = "`nFAILED: build`n$use"
                Answer = $found + 'Build failed:' + '  FAILED: build' + "  $use" }
            @{ Name = 'a check that failed'; Ran = $checks, $build; Payload = $mine; Fails = 'run.py'; Says = 'docs: a broken link'
                Answer = $found + 'Documentation and red-line checks failed:' + '  docs: a broken link' }
        )
    foreach ($case in $cases) { $case.Hook = Start-StopCheck $case.Payload $case.Fails $case.Says }
    foreach ($case in $cases) {
        $answer = if ($case.Answer) { $case.Answer } else { 'exit 0' }
        Assert-Same $case.Name (@($answer) + $case.Ran) (Wait-StopCheck $case.Hook)
    }

    # Which of the changed files are of the session.
    Set-Location -LiteralPath $project
    $small = 'Engine/New Folder/Small.cpp'
    $changed = @($small, 'docs/Ação.md')
    $agent = @{ Tool = 'Agent'; Input = @{ prompt = 'Go' }; Start = -90; End = -80 }
    $withAgent = New-History @($agent)
    $null = New-History @((New-Edit $code)) '' (($withAgent -replace '\.jsonl$', '') + '\subagents\agent-1.jsonl')
    foreach ($case in @(
            @{ Name = 'another way to write the path of the file'; Own = @($small); History = New-History @((New-Edit $code.ToUpper().Replace('\', '/'))) }
            @{ Name = 'a file with the same name in another folder'; Own = @(); History = New-History @((New-Edit (Join-Path $root 'Other\Small.cpp'))) }
            @{ Name = 'a notebook'; Own = @($small); History = New-History @(@{ Tool = 'NotebookEdit'; Input = @{ notebook_path = $code }; Start = -100; End = -99 }) }
            @{ Name = 'a command that started after the changes'; Own = @(); History = New-History @((New-Command 'git status' 3600 3601)) }
            @{ Name = 'a command in the background that did not end'; Own = $changed; History = New-History @((New-Command 'py watch.py' -3600 $null)) }
            @{ Name = 'a command in the background that ended before'; Own = @(); History = New-History @((New-Command 'py watch.py' -3600 $null -1800)) }
            @{ Name = 'a command in the background that ended after'; Own = $changed; History = New-History @((New-Command 'py watch.py' -3600 $null 3600)) }
            @{ Name = 'a program that a command of Bash left running'; Own = $changed; History = New-History @((New-Command 'py watch.py & echo ok' -3600 -3590)) }
            @{ Name = 'a program that a command of PowerShell left running'; Own = $changed; History = New-History @((New-Command 'Start-Process py' -3600 -3590 $null 'PowerShell')) }
            @{ Name = 'a program that Bash left running after a wait'; Own = $changed; History = New-History @((New-Command 'a & wait; py watch.py &' -3600 -3590)) }
            @{ Name = 'programs that Bash waited for'; Own = @(); History = New-History @((New-Command 'for a in 1 2; do ( py b.py $a ) & done; wait' -3600 -3590)) }
            @{ Name = 'signs that leave nothing running, in Bash'; Own = @(); History = New-History @((New-Command 'a 2>&1 && b &> c; echo "d & e"' -3600 -3590)) }
            @{ Name = 'signs that leave nothing running, in PowerShell'; Own = @(); History = New-History @((New-Command '& "a.exe" b 2>&1 && c' -3600 -3590 $null 'PowerShell')) }
            @{ Name = 'a tool that the hook does not know'; Own = $changed; History = New-History @(@{ Tool = 'mcp__new__write'; Input = @{ a = 1 }; Start = -3600; End = -3590 }) }
            @{ Name = 'tools that change no file'; Own = @(); History = New-History @(
                    @{ Tool = 'AskUserQuestion'; Input = @{ a = 1 }; Start = -60; End = 600 }, @{ Tool = 'mcp__ccd_session__start_session'; Input = @{ a = 1 }; Start = -60; End = 600 }) }
            @{ Name = 'an edit of an agent of the session'; Own = @($small); History = $withAgent }
            @{ Name = 'an agent without a history'; Own = $changed; History = New-History @($agent) }
            @{ Name = 'an edit without a file'; Own = $changed; History = New-History @(@{ Tool = 'Edit'; Input = @{ a = 1 }; Start = -9; End = -8 }) }
            @{ Name = 'a result without its call'; Own = $changed; History = New-History @() '{"type":"user","message":{"content":[{"tool_use_id":"toolu_9","type":"tool_result","content":"ok"}]},"timestamp":"2026-12-27T10:00:00.000Z"}' }
            @{ Name = 'a result written in another way'; Own = $changed; History = New-History @() '{"type":"user","message":{"content":[{"type":"tool_result","id":"toolu_9"}]},"timestamp":"2026-12-27T10:00:00.000Z"}' }
            @{ Name = 'a command without a result'; Own = $changed; History = New-History @() '{"type":"assistant","message":{"content":[{"type":"tool_use","id":"toolu_9","name":"Bash","input":{"command":"git status"}}]},"timestamp":"2026-12-27T10:00:00.000Z"}' }
            @{ Name = 'a call without a time'; Own = $changed; History = New-History @() '{"type":"assistant","message":{"content":[{"type":"tool_use","id":"toolu_9","name":"Read","input":{}}]}}' }
            @{ Name = 'a history that is not there'; Own = $changed; History = (Join-Path $root 'nothing.jsonl') }
        )) {
        Assert-Same $case.Name $case.Own (Get-OwnChanges $changed $case.History)
    }
    $other = Join-Path $root 'other.jsonl'
    Write-Text $other '{"type":"summary","summary":"Nothing of the agent"}'
    Assert-Same 'a history without an answer of the agent' $changed (Get-OwnChanges $changed $other)

    # Claude Code goes on writing to the history while the hook reads it.
    $open = New-History @($before)
    $writer = New-Object System.IO.FileStream($open, 'Open', 'ReadWrite', 'ReadWrite')
    try { Assert-Same 'a history that is open in another program' @() (Get-OwnChanges $changed $open) }
    finally { $writer.Dispose() }

    # Changes that keep the old time of the file, or have none.
    Copy-Item -LiteralPath (Join-Path $outside 'Copied.cpp') -Destination $code
    foreach ($command in 'cp -p a.cpp b.cpp', 'Copy-Item a.cpp b.cpp', 'py -c "import shutil; shutil.copy2(a, b)"') {
        Assert-Same "a copy over the file, with the time of the original: $command" @($small) (Get-OwnChanges @($small) (New-History @((New-Command $command -100 -99))))
    }
    [IO.File]::SetLastWriteTimeUtc($code, $now.AddSeconds(-600))
    Assert-Same 'a file that changed after a copy of the session' @() (Get-OwnChanges @($small) (New-History @((New-Command 'cp a.cpp b.cpp' -3600 -3590))))
    Assert-Same 'a copy, by a script, of a file that the session wrote one second before' @($small) (Get-OwnChanges @($small) (
            New-History @(@{ Tool = 'Write'; Input = @{ file_path = 'C:/drafts/Draft.cpp' }; Start = -700; End = -601 })))
    [IO.File]::SetCreationTimeUtc($code, $now.AddSeconds(-1200))
    Assert-Same 'a file that a script made one second later, with the time of another one' @($small) (
        Get-OwnChanges @($small) (New-History @((New-Command 'py script.py' -1199 -1100))))
    foreach ($name in 'Moved\Moved.cpp', 'Moved') {
        $item = Get-Item -LiteralPath (Join-Path $outside $name)
        $item.CreationTimeUtc = $item.LastWriteTimeUtc = $now.AddDays(-1)
    }
    Move-Item -LiteralPath (Join-Path $outside 'Moved') -Destination (Join-Path $project 'Engine\Moved')
    Assert-Same 'a folder that a script moved here, with its files as they were' @('Engine/Moved/Moved.cpp') (
        Get-OwnChanges @('Engine/Moved/Moved.cpp') (New-History @((New-Command 'py script.py' 0 600))))
    Assert-Same 'a file that was deleted, in a session with a command' @('Engine/Gone.cpp') (Get-OwnChanges @('Engine/Gone.cpp') (New-History @($before)))
    Assert-Same 'a file that was deleted, in a session without one' @() (Get-OwnChanges @('Engine/Gone.cpp') (New-History @()))
}
finally {
    Set-Location -LiteralPath $PSScriptRoot
    Remove-Item -LiteralPath $root -Recurse -Force
}

Write-Output "stop-check tests: $($script:total - $script:failures) of $($script:total) passed."
if ($script:failures -gt 0) { exit 1 }
exit 0
