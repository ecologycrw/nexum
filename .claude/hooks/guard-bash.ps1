# Claude Code PreToolUse hook for the Bash and PowerShell tools.
# Blocks forbidden commands (AGENTS.md, "Proibido") and explains why.
# Exit code 2 blocks the command; the message on stderr is shown to the agent.
# Tests: tests/hooks/guard-bash.tests.ps1. This file is a protected "trava".

try { . (Join-Path $PSScriptRoot 'command-text.ps1') }
catch {
    [Console]::Error.WriteLine('Blocked by guard-bash.ps1: command-text.ps1 could not be loaded, so the command was blocked for safety.')
    exit 2
}

# A redirect (>, >>, Out-File) into the Windows temporary folder: $env:TEMP, $env:TMP or the folder's literal path.
function Get-TemporaryRedirectPattern {
    $roots = @('\$env:TEMP', '\$env:TMP', '\$\{env:TEMP\}', '\$\{env:TMP\}')
    $folder = [IO.Path]::GetTempPath().TrimEnd('\', '/')
    if ($folder) {
        $roots += [regex]::Escape($folder)
        $roots += [regex]::Escape($folder.Replace('\', '/'))
    }
    $rest = '(?:[\\/](?:(?!\.\.)[^"''\s;&|$`(){}])*)?'
    $target = '["'']?(?:' + ($roots -join '|') + ')' + $rest + '["'']?(?=$|[\s;&|])'
    return '(\d?>>?|\bOut-File(\s+-(FilePath|LiteralPath))?)\s*' + $target
}

function Get-GuardViolation {
    param(
        [Parameter(Mandatory = $true)] [AllowEmptyString()] [string] $Command,
        [string] $CurrentBranch = '',
        [string] $Tool = 'Bash'
    )

    $c = ($Command -replace '\s+', ' ').Trim()
    $git = '\bgit\s+(?:-[cC]\s+\S+\s+)*'

    $rules = @(
        @{ Pattern = $git + 'push\b[^;&|]*(\s--force(-with-lease)?\b|\s-[a-zA-Z]*f[a-zA-Z]*\b|\s\+\S)'
           Reason  = 'Force push is forbidden: history is never rewritten. Push normally.' },
        @{ Pattern = $git + 'push\b[^;&|]*[\s:](refs/heads/)?(main|master)(\s|$|[;&|])'
           Reason  = 'Nobody pushes to main or master. Push the slice branch and open a pull request.' },
        @{ Pattern = $git + 'push\b[^;&|]*\s(--all|--mirror|--delete|-d)\b'
           Reason  = 'Pushing all branches, mirroring or deleting remote branches is forbidden.' },
        @{ Pattern = $git + 'push\b[^;&|]*\s:\S'
           Reason  = 'Deleting remote branches is forbidden.' },
        @{ Pattern = '--no-verify\b'
           Reason  = 'Skipping the Git hooks (--no-verify) is forbidden. Fix what the hook reports.' },
        @{ Pattern = $git + 'commit\b[^;&|]*\s-[a-zA-Z]*n[a-zA-Z]*\b'
           Reason  = 'git commit -n skips the Git hooks and is forbidden. Fix what the hook reports.' },
        @{ Pattern = '--no-gpg-sign\b|commit\.gpgsign|core\.hookspath|\bgpg\.format\b|user\.signingkey'
           Reason  = 'Changing the Git hooks or commit signing is forbidden.' },
        @{ Pattern = $git + 'config\b(?![^;&|]*(--get|--list|\s-l\b))'
           Reason  = 'git config is reserved for the owner. To read a value, use: git config --get <key>.' },
        @{ Pattern = $git + '(rebase|filter-branch|filter-repo|update-ref|replace)\b'
           Reason  = 'Rewriting history is forbidden. Make a new commit instead.' },
        @{ Pattern = $git + 'commit\b[^;&|]*--amend\b'
           Reason  = 'git commit --amend rewrites history and is forbidden. Make a new commit instead.' },
        @{ Pattern = $git + 'reset\b[^;&|]*--hard\b'
           Reason  = 'git reset --hard can destroy work and is forbidden. Ask the owner.' },
        @{ Pattern = $git + 'branch\b[^;&|]*\s(-d|--delete)\b'
           Reason  = 'Deleting branches is forbidden.' },
        @{ Pattern = $git + 'clean\b[^;&|]*\s-[a-zA-Z]*f'
           Reason  = 'git clean -f deletes untracked files and is forbidden. Ask the owner.' },
        @{ Pattern = $git + 'merge(?=\s|$)(?![^;&|]*--ff-only\b)'
           Reason  = 'Only a fast-forward merge is allowed (git merge --ff-only), and only after an explicit yes from the owner (docs/WORKFLOW.md, "O merge").' },
        @{ Pattern = '\bgh\s+(auth|api|secret|variable|ruleset)\b'
           Reason  = 'gh auth, gh api, secrets, variables and rulesets are reserved for the owner.' },
        @{ Pattern = '\bgh\s+pr\s+(merge|review)\b'
           Reason  = 'Only the owner reviews and merges pull requests, in the browser.' },
        @{ Pattern = '\bgh\s+repo\s+(edit|delete|rename|archive)\b'
           Reason  = 'Repository settings are reserved for the owner.' },
        @{ Pattern = '\b(GH_TOKEN|GITHUB_TOKEN|GH_ENTERPRISE_TOKEN)\b|\bGIT_[A-Z_]+\s*=|\$env:(GIT_|GH_)|\benv\s+-u\b'
           Reason  = 'Changing Git or GitHub credentials and environment variables is forbidden.' },
        @{ Pattern = '\.ssh[/\\]'
           Reason  = 'Reading or changing SSH keys is forbidden.' }
    )

    foreach ($rule in $rules) {
        if ($c -match $rule.Pattern) {
            return $rule.Reason
        }
    }

    if (($CurrentBranch -eq 'main' -or $CurrentBranch -eq 'master') -and $c -match ($git + 'commit\b')) {
        return 'Committing directly on main is forbidden. Switch to the slice branch (fatia/NNNN-name).'
    }

    # A push without a branch name sends the current branch.
    $pushesCurrentBranch = $git + 'push(\s+-\S+)*(\s+origin)?(\s+HEAD)?\s*($|[;&|])'
    if (($CurrentBranch -eq 'main' -or $CurrentBranch -eq 'master') -and $c -match $pushesCurrentBranch) {
        return 'Nobody pushes to main or master. Switch to the slice branch (fatia/NNNN-name).'
    }

    # Protected files ("travas") must be changed with the editing tools, which ask the owner first.
    $protected = '(\.(claude|githooks|github)([/\\\s"'']|$)|\bAGENTS\.md|\bCLAUDE\.md|\bcmake[/\\]|CMakePresets\.json|vcpkg(-configuration)?\.json|\.clang-(format|tidy)|\.editorconfig|scripts[/\\]dev\.py|scripts[/\\]checks|tests[/\\]architecture|tests[/\\]hooks|tests[/\\]visual[/\\]approved|docs[/\\]referencia|docs[/\\](VISION|ROADMAP|VISUAL)\.md)'
    if ($c -notmatch $protected) { return $null }
    # Not writes: discarded output, arrows in code, and e-mail addresses such as the Co-Authored-By line.
    $withoutHarmlessRedirects = $c -replace '\d?>&\d|\d?>\s*(/dev/null|\$null|nul)\b|=>|->|<[^<>\s]+@[^<>\s]+>', ' '
    # Not writes either: saving output in the Windows temporary folder with > or Out-File. Only a literal path is
    # accepted, with no "..", no variable after the folder and nothing glued after it, so it cannot reach a lock.
    # Moving, copying or deleting into that folder is still a write (P-0012).
    $withoutHarmlessRedirects = $withoutHarmlessRedirects -replace (Get-TemporaryRedirectPattern), ' '
    # A > inside quotes is text, such as the >= of a filter, unless the command runs another command from that text.
    # The -c and the -e of a program that only reads, such as grep -c, are not those of bash -c. Two of them have an
    # option that runs another program (rg --pre and git grep -O), and with it they are like any other.
    $runsInnerCommand = '(^|[\s"''])-(c|e|Command|EncodedCommand|ec|ArgumentList)\b|--eval\b|\b(eval|iex|Invoke-Expression|Start-Process)\b|\bcmd(\.exe)?\s+/c\b'
    $onlyReads = '^(?:git\s+(?:-C\s+(?:"[^"]*"|''[^'']*''|\S+)\s+)?grep|[ef]?grep|rg|wc|cut|head|tail|uniq)(?=\s)(?!.*(?:--pre\b|--open-files|(?-i:\s-O)))'
    $runs = $false
    foreach ($part in (Get-RunParts -Command $Command -Tool $Tool)) {
        $reads = ($part.Text -replace $script:BeforeProgram, '') -match $onlyReads
        if ($part.RunsText -or (-not $reads -and (ConvertFrom-PlainText $part.Text) -match $runsInnerCommand)) { $runs = $true }
    }
    if (-not $runs) {
        $withoutHarmlessRedirects = [regex]::Replace($withoutHarmlessRedirects, '''[^'']*''|"[^"]*"',
            [System.Text.RegularExpressions.MatchEvaluator] { param($quoted) $quoted.Value.Replace('>', '_') })
    }
    $write = '(>|\bsed\s[^;&|]*-i|\btee\b|\b(rm|mv|cp|truncate|del|rmdir)\s|Set-Content|Add-Content|Out-File|Remove-Item|Move-Item|Copy-Item|New-Item|Rename-Item|' + $git + '(rm|mv|checkout|restore|apply)\b)'
    if ($withoutHarmlessRedirects -match $write) {
        return 'Protected files (travas) cannot be changed from the terminal. Use the editing tools, which ask the owner first, and explain why the change is needed.'
    }

    return $null
}

# P-0072: cmake --build, ctest and the test programs run only through scripts/dev.py, which prepares their environment.
# Only the first word of each command counts, so a text that names them passes, unless another shell runs that text.
# MuClient, muimport and visualproof are not tests. The build with the profiler and the fuzzing of Linux have no command
# in the script (docs/setup/DEV.md), so they pass too.
function Get-DirectRunViolation {
    param([AllowEmptyString()] [string] $Command, [string] $Tool = 'Bash')

    $folderOfProfiler = 'build[\\/][\w-]*profiler\b'
    $profiler = if ($Command -match $folderOfProfiler) { $Matches[0].Replace('\', '/') } else { '' }
    foreach ($run in (Get-RunParts -Command $Command -Tool $Tool)) {
        $part = $run.Text -replace $script:BeforeProgram, ''
        $called = $run.Text.Substring(0, $run.Text.Length - $part.Length) -match '&|Start-Process'
        if ($part -notmatch '^(?:"[^"]*"|''[^'']*''|[^\s"''])+') { continue }
        $word = $Matches[0]
        # In PowerShell, a text between quotes is only a text, unless & runs it.
        if ($run.Tool -eq 'PowerShell' -and -not $called -and $word -match '^["'']') { continue }
        $path = ($word -replace '["'']', '').Replace('\', '/')
        if ($path -notmatch '^(?<folder>[^=,]*/)?(?<name>[\w-]+)(\.exe)?$') { continue }
        $folder = $Matches['folder']
        $name = $Matches['name']
        $rest = $part.Substring($word.Length)

        $right = ''
        if ($name -eq 'ctest') {
            $right = 'test'
            if ($rest -cmatch '\s(?:-L|--label-regex)[=\s]\s*["'']?\^?(?<label>[\w-]+)\$?["'']?(?=\s|$)') {
                $right = "one --label $($Matches['label'])"
            }
            elseif ($rest -cmatch '\s(?:-R|--tests-regex)[=\s]\s*["'']?\^?(?<test>[A-Za-z][\w-]*)\$?["'']?(?=\s|$)') {
                $right = "one $($Matches['test'])"
            }
        }
        elseif ($name -eq 'cmake' -and ($rest -replace '"[^"]*"|''[^'']*''', '""') -match '\s--build(?=[=\s]|$)') {
            $withoutCommand = '\s--preset[=\s]\s*linux-fuzz\b|\s--build[=\s]\s*(?:"[^"]*|''[^'']*|\S*)(?:linux-fuzz|profiler)\b'
            if ($rest -match $withoutCommand) { continue }
            $right = 'build'
            if ($rest -cmatch '\s(?:-t|--target)[=\s]\s*(?<target>[\w-]+)') { $right = "one $($Matches['target'])" }
        }
        elseif ($folder -and ($name -match '_(tests|seeds)$' -or $folder -match '(^|/)build/(.*/)?tests/')) {
            $right = "one $name"
        }
        if (-not $right) { continue }

        # The script does not know the folder of the profiler, so its commands would answer for another build.
        if ($profiler -and ($part -match $folderOfProfiler -or $part -notmatch '\s--preset\b|build[\\/]')) {
            if ($right -eq 'build') { $right = 'test' }
            return "The folder of the profiler has no command in scripts/dev.py, and its tests run only in the CI (docs/TECH_DEBT.md, TD-0012). Run: cmake --build $profiler (from the folder of the project; docs/setup/DEV.md, `"Profiler`"), and then the MuClient of that folder. To test, use the usual build: py scripts/dev.py $right."
        }
        if ($part -match '-release\b') { $right = 'release' }
        elseif ($part -match '-asan\b') { $right = if ($right -like 'one *') { "$right --sanitize" } else { 'sanitize' } }
        return "Do not call cmake --build, ctest or a test program directly: outside the environment that scripts/dev.py prepares, they have already erased the configuration of a build folder and opened error windows on the owner's screen. Run: py scripts/dev.py $right (one takes a target or a test, or --label NAME, with --case TEXT, --sanitize and --repeat N; on Linux, python3 in the place of py; docs/setup/DEV.md)."
    }
    return $null
}

if ($MyInvocation.InvocationName -ne '.') {
    try {
        $payload = [Console]::In.ReadToEnd().TrimStart([char]0xFEFF) | ConvertFrom-Json
        $command = [string]$payload.tool_input.command
    }
    catch {
        [Console]::Error.WriteLine('Blocked by guard-bash.ps1: the command could not be read, so it was blocked for safety.')
        exit 2
    }

    if ([string]::IsNullOrWhiteSpace($command)) {
        exit 0
    }

    $branch = ''
    try {
        if ($env:CLAUDE_PROJECT_DIR) { Set-Location -LiteralPath $env:CLAUDE_PROJECT_DIR }
        $branch = [string](git rev-parse --abbrev-ref HEAD 2>$null)
    }
    catch {
        $branch = ''
    }

    try {
        $tool = [string]$payload.tool_name
        $reason = Get-GuardViolation -Command $command -CurrentBranch $branch.Trim() -Tool $tool
        if (-not $reason) {
            $reason = Get-DirectRunViolation -Command $command -Tool $tool
        }
    }
    catch {
        $reason = "the command could not be understood, so it was blocked for safety: $($_.Exception.Message)"
    }
    if ($reason) {
        [Console]::Error.WriteLine("Blocked by .claude/hooks/guard-bash.ps1: $reason")
        exit 2
    }

    exit 0
}
