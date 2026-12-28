# Tests for .claude/hooks/guard-bash.ps1. Runs in the CI (Windows) and locally through py scripts/dev.py pytests.
# This file is a protected "trava".

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\.claude\hooks\guard-bash.ps1')

$blocked = @(
    'git push --force origin fatia/0000-x',
    'git push -f',
    'git push -uf origin fatia/0000-x',
    'git push --force-with-lease',
    'git push origin +fatia/0000-x',
    'git push origin main',
    'git push -u origin main',
    'git push origin HEAD:main',
    'git push origin fatia/0000-x:refs/heads/main',
    'git push origin master',
    'git push --all origin',
    'git push --mirror origin',
    'git push origin --delete fatia/0000-x',
    'git push origin :fatia/0000-x',
    'git push --no-verify',
    'git commit --no-verify -m "x"',
    'git commit -n -m "x"',
    'git -c core.hooksPath=/dev/null commit -m "x"',
    'git commit --no-gpg-sign -m "x"',
    'git config user.email x@example.com',
    'git config --global user.name x',
    'git config core.hooksPath other',
    'git rebase main',
    'git commit --amend -m "x"',
    'git reset --hard HEAD~1',
    'git branch -D fatia/0000-x',
    'git branch --delete fatia/0000-x',
    'git clean -fdx',
    'git merge fatia/0000-x',
    'git merge --squash fatia/0000-x',
    'git merge --no-ff fatia/0000-x',
    'git switch main && git merge fatia/0000-x',
    'gh auth login',
    'gh auth switch',
    'gh api repos/owner/repo/rulesets',
    'gh pr merge 1 --squash',
    'gh pr review 1 --approve',
    'gh repo edit --visibility private',
    'GH_TOKEN=abc gh pr list',
    'export GIT_DIR=/tmp/other',
    '$env:GH_TOKEN = "x"',
    'env -u GH_TOKEN gh pr list',
    'cat ~/.ssh/id_ed25519',
    'echo x > .claude/settings.json',
    "sed -i 's/a/b/' .githooks/pre-commit",
    'rm -rf .github',
    'Set-Content -Path AGENTS.md -Value x',
    'cp other.json vcpkg.json',
    'cp other.json vcpkg-configuration.json',
    'echo x > CMakePresets.json',
    "sed -i 's/a/b/' cmake/NexumModule.cmake",
    'git checkout -- .clang-tidy',
    'echo x >> .clang-format',
    'rm scripts/dev.py',
    'rm -rf scripts/checks',
    'echo bmd >> scripts/checks/forbidden_terms.txt',
    'rm -rf tests/architecture',
    'echo x >> docs/ROADMAP.md',
    'echo x >> docs/VISION.md',
    'echo x >> docs/VISUAL.md',
    'cp new.md docs/referencia/especificacao-engine-propria-caminho-b.md',
    'Copy-Item new.md docs\referencia\especificacao-engine-propria-caminho-b.md',
    'cp new.png tests/visual/approved/scene.png',
    'rm -rf tests/visual/approved',
    'mv tests/hooks/guard-bash.tests.ps1 /tmp/',
    # Escape attempts around the temporary folder and the quotes that P-0012 opened.
    'echo x > $env:TEMP\..\AGENTS.md',
    'echo x > "$env:TEMP\..\..\AGENTS.md"',
    '$rest = ''\..\AGENTS.md''; echo x > $env:TEMP\a$rest',
    'echo x > $env:TEMP\log.txt; echo y > AGENTS.md',
    'py scripts/dev.py verify > $env:TEMP\log.txt && cp $env:TEMP\x.json vcpkg.json',
    'mv AGENTS.md $env:TEMP\',
    'Move-Item CLAUDE.md $env:TEMP\old.md',
    'cp $env:TEMP\new.md AGENTS.md',
    'echo x | Out-File -FilePath AGENTS.md',
    'echo x | Out-File -FilePath "$env:TEMP\a.txt"AGENTS.md',
    "echo 'x' > AGENTS.md",
    'echo "a >= b" > docs/ROADMAP.md',
    'bash -c "echo x > AGENTS.md"',
    'sh -c ''echo x > .claude/settings.json''',
    'pwsh -Command "echo x > CMakePresets.json"',
    'powershell -c "echo x > AGENTS.md"',
    'cmd /c "echo x > AGENTS.md"',
    'Invoke-Expression "echo x > AGENTS.md"',
    'iex ''echo x > AGENTS.md''',
    'eval "echo x > AGENTS.md"',
    'perl -e "open(F, ''>AGENTS.md'')"',
    'Start-Process pwsh -ArgumentList "-c echo x > AGENTS.md"',
    # Beside the grep -c that passes: a shell in the same line or inside its quotes, the other forms of giving a text to a
    # shell, and the program of another language that calls one.
    'grep -c x docs/STATUS.md; bash -c "echo x > AGENTS.md"',
    'grep -c "$(bash -c ''echo x > AGENTS.md'')" docs/STATUS.md',
    'grep -c x docs/STATUS.md > AGENTS.md',
    'rg --pre "bash -c ''echo x > AGENTS.md''" x docs',
    'git grep -O"bash -c ''echo x > AGENTS.md''" x',
    'bash -lc "echo x > AGENTS.md"',
    'bash <<< "echo x > AGENTS.md"',
    'echo "echo x > AGENTS.md" | bash',
    "py - <<'EOF'`nimport subprocess`nsubprocess.run(['bash', '-c', 'echo x > AGENTS.md'])`nEOF"
)

$allowed = @(
    'git status --short',
    'git push',
    'git push -u origin fatia/0000-fundacao',
    'git push origin fatia/0000-main-loop',
    'git commit -q -m "feat(0000): T01 add the tick clock"',
    'git commit -m "docs(prep): update AGENTS.md" -m "Co-Authored-By: Claude <noreply@anthropic.com>"',
    'git add .claude/skills/situacao/SKILL.md',
    'git config --get user.name',
    'git log --oneline -5',
    'git diff main...HEAD',
    'git merge-base main HEAD',
    'git switch -c fatia/0000-fundacao',
    'gh pr create --base main --head fatia/0000-x --title "Fatia 0" --body-file body.md',
    'gh pr view --json state',
    'gh pr checks',
    'py scripts/dev.py verify',
    'py scripts/dev.py verify 2>&1 | tail -5',
    'py scripts/checks/run.py all > /dev/null',
    'cmake --preset windows-dev',
    'cat .claude/settings.json',
    'cat docs/referencia/README.md',
    'grep -r "CA-01" tests/',
    'echo hello > notes.txt',
    # Writes that P-0012 freed: output saved in the temporary folder, and a > inside quotes.
    'py scripts/dev.py verify 2>&1 | Out-File -FilePath $env:TEMP\verify.txt -Encoding utf8',
    'py scripts/dev.py verify > $env:TEMP\verify.txt',
    'py scripts/dev.py verify >> "$env:TEMP\claude\verify.txt"',
    'py scripts/dev.py verify | Out-File ${env:TMP}/verify.txt',
    "py scripts/dev.py verify > $(([IO.Path]::GetTempPath()).TrimEnd('\'))\claude\verify.txt",
    "awk '`$2 >= 3' docs/ROADMAP.md",
    'Select-String -Path AGENTS.md -Pattern "a > b"',
    'git commit -m "docs: say that a >= b in AGENTS.md"',
    # The -c and the -e of a program that only reads are not those of a shell (P-0080).
    'grep -c "a > b" scripts/dev.py',
    'grep -E "<Name>|<Type>" cmake/NexumModule.cmake',
    'LC_ALL=C grep -e "a > b" AGENTS.md',
    'git grep -c "a > b" -- scripts/checks',
    'git diff main -- AGENTS.md | grep -c "^[<>]"',
    'wc -c AGENTS.md; echo "a > b"',
    'powershell -NoProfile -File tools/check.ps1 -Filter "a > b" AGENTS.md'
)

$failures = 0

foreach ($command in $blocked) {
    if (-not (Get-GuardViolation -Command $command -CurrentBranch 'fatia/0000-x')) {
        Write-Output "FAIL (should be blocked): $command"
        $failures++
    }
}

foreach ($command in $allowed) {
    $reason = Get-GuardViolation -Command $command -CurrentBranch 'fatia/0000-x'
    if ($reason) {
        Write-Output "FAIL (should be allowed): $command -> $reason"
        $failures++
    }
}

if (-not (Get-GuardViolation -Command 'git commit -m "x"' -CurrentBranch 'main')) {
    Write-Output 'FAIL (should be blocked): commit while on main'
    $failures++
}

$blockedOnMain = @('git push', 'git push origin', 'git push origin HEAD', 'git push -u origin HEAD', 'git merge fatia/0000-x')
foreach ($command in $blockedOnMain) {
    if (-not (Get-GuardViolation -Command $command -CurrentBranch 'main')) {
        Write-Output "FAIL (should be blocked while on main): $command"
        $failures++
    }
}

# On main, only these are allowed: pushing a slice branch, updating main and the fast-forward merge after the
# owner's yes (docs/WORKFLOW.md, "O merge"), which does not commit on main.
$allowedOnMain = @('git push -u origin fatia/0000-x', 'git pull --ff-only', 'git switch main', 'git merge --ff-only fatia/0000-x')
foreach ($command in $allowedOnMain) {
    $reason = Get-GuardViolation -Command $command -CurrentBranch 'main'
    if ($reason) {
        Write-Output "FAIL (should be allowed while on main): $command -> $reason"
        $failures++
    }
}

# CA-01 of specs/0009-andar/spec.md (P-0072): cmake --build, ctest and the test programs of build/ run only through
# scripts/dev.py. Each refusal says the right command. 'Any' is a command that both tools read the same way.
$tests = 'build/windows-dev/Games/MuOnline/Tests'
$dollar = '$'
$directRuns = @(
    @('Any', 'cmake --build --preset windows-dev', 'py scripts/dev.py build'),
    @('Any', 'cmake --build build/windows-dev', 'py scripts/dev.py build'),
    @('Any', 'cmake.exe --build --preset windows-dev --target muonline_tests', 'py scripts/dev.py one muonline_tests'),
    @('Any', 'cmake --build --preset windows-asan --target muonline_tests', 'py scripts/dev.py one muonline_tests --sanitize'),
    @('Any', 'cmake --build --preset=linux-dev -t nexum_core_tests', 'py scripts/dev.py one nexum_core_tests'),
    @('Any', 'cmake --build --preset windows-release', 'py scripts/dev.py release'),
    @('Any', 'ctest --preset windows-dev', 'py scripts/dev.py test'),
    @('Any', 'ctest --preset windows-asan', 'py scripts/dev.py sanitize'),
    @('Any', 'ctest', 'py scripts/dev.py test'),
    @('Any', 'ctest --preset windows-dev -L openmu', 'py scripts/dev.py one --label openmu'),
    @('Any', 'ctest --preset windows-dev -L real-cache --output-on-failure', 'py scripts/dev.py one --label real-cache'),
    @('Any', 'ctest --preset windows-dev -R "^muonline_tests$"', 'py scripts/dev.py one muonline_tests'),
    @('Any', 'ctest --preset windows-dev -R visual_proof_0008_map_tool', 'py scripts/dev.py one visual_proof_0008_map_tool'),
    @('Any', 'ctest --preset windows-dev -R "^(muonline_tests|nexum_core_tests)$"', 'py scripts/dev.py test'),
    @('Any', "./$tests/muonline_tests.exe", 'py scripts/dev.py one muonline_tests'),
    @('Any', "$tests/muonline_tests.exe --test-case='*wall*' | tail -5", 'py scripts/dev.py one muonline_tests'),
    @('Any', './build/windows-asan/Engine/Core/Tests/nexum_core_tests.exe', 'py scripts/dev.py one nexum_core_tests --sanitize'),
    @('Any', './build/windows-release/Kit/GridRpg/Tests/nexum_gridrpg_tests.exe', 'py scripts/dev.py release'),
    @('Any', './build/windows-dev/tests/support/nexum_failing_seed_program.exe', 'py scripts/dev.py one nexum_failing_seed_program'),
    @('Any', "cd $tests; ./muonline_recording_seeds.exe", 'py scripts/dev.py one muonline_recording_seeds'),
    # Anywhere in the line, a command starts after a separator, a new line, a parenthesis or a brace.
    @('Any', 'git status && ctest --preset windows-dev', 'py scripts/dev.py test'),
    @('Any', 'git status || cmake --build --preset windows-dev', 'py scripts/dev.py build'),
    @('Any', 'py scripts/dev.py build | ctest --preset windows-dev', 'py scripts/dev.py test'),
    @('Any', "git status`nctest --preset windows-dev", 'py scripts/dev.py test'),
    @('Any', "git commit -m `"docs: say it's done`"; ctest --preset windows-dev", 'py scripts/dev.py test'),
    @('Any', "echo ${dollar}(ctest --preset windows-dev)", 'py scripts/dev.py test'),
    @('PowerShell', ".\$($tests.Replace('/', '\'))\muonline_tests.exe", 'py scripts/dev.py one muonline_tests'),
    @('PowerShell', "& `".\$tests\muonline_tests.exe`" --count", 'py scripts/dev.py one muonline_tests'),
    @('PowerShell', "${dollar}shown = & 'C:/The Nexum/$tests/muonline_tests.exe'", 'py scripts/dev.py one muonline_tests'),
    @('PowerShell', "foreach (${dollar}round in 1..31) { .\$tests\muonline_tests.exe }", 'py scripts/dev.py one muonline_tests'),
    @('PowerShell', "${dollar}env:NEXUM_OPENMU_ADDRESS = `"127.0.0.1:44406`"`nctest --preset windows-dev -L openmu", 'py scripts/dev.py one --label openmu'),
    @('PowerShell', "& `"C:\Program Files\CMake\bin\ctest.exe`" --preset windows-dev", 'py scripts/dev.py test'),
    @('PowerShell', "cmake ```n  --build --preset windows-dev", 'py scripts/dev.py build'),
    @('Bash', "`"/c/The Nexum/$tests/muonline_tests.exe`" --count", 'py scripts/dev.py one muonline_tests'),
    @('Bash', "`"${dollar}PWD`"/$tests/muonline_tests.exe", 'py scripts/dev.py one muonline_tests'),
    @('Bash', 'NEXUM_OPENMU_ADDRESS=127.0.0.1:44406 ctest --preset windows-dev -L openmu', 'py scripts/dev.py one --label openmu'),
    @('Bash', "for round in 1 2 3; do ./$tests/muonline_tests.exe; done", 'py scripts/dev.py one muonline_tests'),
    @('Bash', 'time timeout 600 ctest --preset linux-dev', 'py scripts/dev.py test'),
    @('Bash', "cmake \`n  --build --preset windows-dev", 'py scripts/dev.py build'),
    # CA-03 of specs/0010-chao-em-3d/spec.md (P-0080): inside the text that another shell runs.
    @('Any', 'bash -c "ctest --preset windows-dev"', 'py scripts/dev.py test'),
    @('Any', "bash -o pipefail -lc 'git status && ctest --preset windows-dev -R muonline_tests'", 'py scripts/dev.py one muonline_tests'),
    @('Any', "& `"C:/Program Files/Git/bin/bash.exe`" -c 'ctest'", 'py scripts/dev.py test'),
    @('Any', 'powershell -NoProfile -Command "ctest --preset windows-dev"', 'py scripts/dev.py test'),
    @('Any', 'powershell -ExecutionPolicy Bypass "ctest --preset windows-dev"', 'py scripts/dev.py test'),
    @('Any', 'pwsh -NoProfile -c cmake --build build/windows-dev', 'py scripts/dev.py build'),
    @('Any', 'cmd //c "cmake --build --preset windows-dev"', 'py scripts/dev.py build'),
    @('Any', "docker exec -e A=b box bash -lc `". /work/env.sh && xvfb-run --auto-servernum --server-args='-screen 0 1280x1024x24' ctest --preset linux-asan`"", 'py scripts/dev.py sanitize'),
    @('Any', "wsl -d Ubuntu -- bash -c 'cmake --build --preset linux-dev'", 'py scripts/dev.py build'),
    @('Any', 'docker exec box ctest --preset linux-asan', 'py scripts/dev.py sanitize'),
    @('Any', 'wsl -d Ubuntu -- cmake --build --preset linux-dev --target nexum_core_tests', 'py scripts/dev.py one nexum_core_tests'),
    @('Any', 'docker exec -e A=b box /work/build/linux-dev/Engine/Core/Tests/nexum_core_tests', 'py scripts/dev.py one nexum_core_tests'),
    @('Any', 'echo muonline_tests | xargs -n 1 ctest --preset windows-dev -R', 'py scripts/dev.py test'),
    @('Any', "bash -c `"bash -c 'ctest'`"", 'py scripts/dev.py test'),
    @('Any', 'bash -c -e "ctest --preset windows-dev"', 'py scripts/dev.py test'),
    @('Any', 'xvfb-run --auto-servernum ctest --preset linux-dev', 'py scripts/dev.py test'),
    @('Any', "stdbuf -oL ./$tests/muonline_tests.exe", 'py scripts/dev.py one muonline_tests'),
    @('Any', "echo `"the tests: ${dollar}(ctest --preset windows-dev)`"", 'py scripts/dev.py test'),
    @('Any', "echo `"${dollar}(echo `"${dollar}(ctest --preset windows-dev)`")`"", 'py scripts/dev.py test'),
    @('Any', 'echo "ctest --preset windows-dev" | bash', 'py scripts/dev.py test'),
    @('PowerShell', "cmd /c `"call ```"${dollar}vcvars```" >nul && cmake --build --preset windows-release`"", 'py scripts/dev.py release'),
    @('PowerShell', 'Invoke-Expression "ctest --preset windows-dev"', 'py scripts/dev.py test'),
    @('PowerShell', 'Invoke-Expression -Command "ctest --preset windows-dev"', 'py scripts/dev.py test'),
    @('PowerShell', "'ctest --preset windows-dev' | iex", 'py scripts/dev.py test'),
    @('PowerShell', "bash -c '`"$tests/muonline_tests.exe`" --count'", 'py scripts/dev.py one muonline_tests'),
    @('PowerShell', "@'`ncd build/windows-dev`nctest`n'@ | wsl bash", 'py scripts/dev.py test'),
    @('PowerShell', "@`"`nthe tests: ${dollar}(ctest)`n`"@", 'py scripts/dev.py test'),
    @('PowerShell', 'Start-Process ctest -ArgumentList "--preset","windows-dev"', 'py scripts/dev.py test'),
    @('PowerShell', "Start-Process -NoNewWindow -FilePath `"$tests/muonline_tests.exe`"", 'py scripts/dev.py one muonline_tests'),
    @('Bash', 'eval "ctest --preset windows-dev"', 'py scripts/dev.py test'),
    @('Bash', 'echo "the tests: `ctest --preset windows-dev`"', 'py scripts/dev.py test'),
    @('Bash', 'shown=`ctest --preset windows-dev`', 'py scripts/dev.py test'),
    @('Bash', 'bash -c "powershell -Command \"ctest --preset windows-dev\""', 'py scripts/dev.py test'),
    @('Bash', "bash <<'EOF'`ncd build/windows-dev`nctest`nEOF", 'py scripts/dev.py test'),
    @('Bash', "cat <<'EOF' | bash`nctest`nEOF", 'py scripts/dev.py test'),
    @('Bash', "bash <<< 'ctest'", 'py scripts/dev.py test'),
    @('Bash', "cat <<EOF`n${dollar}(ctest)`nEOF", 'py scripts/dev.py test'),
    # The build of the profiler passes, and the tests of the usual build beside it do not.
    @('Any', 'cmake --build build/windows-profiler; ctest --preset windows-dev', 'py scripts/dev.py test')
)

$notDirectRuns = @(
    # The commands of docs/setup/DEV.md.
    @('Any', 'py scripts/dev.py one muonline_tests --case "ctest; cmake --build" --repeat 31'),
    @('Any', 'py scripts/dev.py one nexum_core_tests --sanitize'),
    @('Any', 'py scripts/dev.py one --label openmu'),
    @('Any', 'cmake --preset windows-dev -B build/windows-profiler -DNEXUM_PROFILER=ON'),
    @('Any', 'cmake --build build/windows-profiler'),
    @('Any', 'cmake --build "C:/The Nexum/build/linux-profiler"'),
    @('Any', 'cmake --preset linux-fuzz'),
    @('Any', 'cmake --build --preset linux-fuzz --target nexum_fuzz_targets'),
    @('Any', './build/linux-fuzz/fuzz/muonline_recording_fuzz Games/MuOnline/Tests/FuzzSeeds/Recording'),
    @('Any', './build/windows-dev/Games/MuOnline/App/MuClient.exe --authoring --map --cache cache/mu'),
    @('Any', './build/windows-dev/Games/MuOnline/Tools/MuImport/muimport.exe check --data "X"'),
    @('Any', './build/windows-dev/Tools/VisualProof/visualproof.exe a.png b.png --tolerance 1'),
    @('PowerShell', '.\build\windows-dev\Games\MuOnline\App\MuClient.exe --connect 127.0.0.1:44406 --account test0'),
    @('Any', 'docker compose -f tests/integration/openmu/compose.yaml up -d'),
    @('Bash', 'xvfb-run --auto-servernum python3 scripts/dev.py verify'),
    @('Any', 'cmake -P Engine/Render/WriteShader.cmake'),
    @('Any', 'cmake --version'),
    # Texts that name them: a commit message, a search, a listing and a text between quotes.
    @('Any', 'git commit -m "feat(0009): refuse ctest; cmake --build now has a command"'),
    @('Any', "git commit -m `"feat(0009): refuse it`n`nctest --preset windows-dev`ncmake --build build`""),
    @('Any', "git commit -m 'the programs; $tests/muonline_tests.exe | ctest'"),
    @('Any', 'git log --oneline --grep "cmake --build"'),
    @('Any', 'git log --oneline | grep ctest'),
    @('Any', 'grep -rn "ctest\|cmake --build" docs'),
    @('Any', 'rg ctest docs'),
    @('Any', 'echo "ctest; ctest"'),
    @('Any', "ls -l $tests/muonline_tests.exe"),
    @('Any', "git diff -- $tests"),
    @('Any', "# don't run ctest here`ngit commit -m 'say it; ctest is refused'"),
    @('Any', 'cmake -DNOTE="without --build here" --preset windows-dev'),
    @('Bash', "git commit -F - <<'EOF'`nfeat(0009): it's refused`n`nctest --preset windows-dev`n./$tests/muonline_tests.exe`nEOF"),
    @('Bash', "git commit -m `"${dollar}(cat <<'EOF'`nfeat(0009): the `"right`" command`n`nctest is refused`nEOF`n)`" && git status"),
    @('Bash', 'git commit -m "say \"ctest\"; ctest is refused"'),
    @('Bash', 'git commit -m "say \`ctest\`" -m "x; ctest"'),
    @('Bash', "program=`"$tests/muonline_tests.exe`""),
    @('PowerShell', "git commit -m @'`nfeat(0009): it's refused`n`nctest --preset windows-dev`n'@"),
    @('PowerShell', "git commit -m @`"`nthe `"right`" command`nctest is refused`n`"@"),
    @('PowerShell', 'git commit -m "say `"ctest`"; ctest is refused"'),
    @('PowerShell', "${dollar}program = `"$tests\muonline_tests.exe`""),
    @('PowerShell', "'$tests/muonline_tests.exe' | Test-Path"),
    @('PowerShell', 'Select-String -Path docs\*.md -Pattern "ctest"'),
    # The profiler of docs/setup/DEV.md since the slice 10, whole, and on Linux.
    @('PowerShell', ((@(
                    '$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath',
                    '& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation',
                    '$env:VSLANG = "1033"',
                    'cmake --fresh --preset windows-dev -B build/windows-profiler -DNEXUM_PROFILER=ON "-DCMAKE_CXX_COMPILER_LAUNCHER=cmake;-E;env;VSLANG=1033"',
                    'cmake --build build/windows-profiler') -join "`n"))),
    @('Any', 'cmake --preset linux-dev -B build/profiler -DNEXUM_PROFILER=ON && cmake --build build/profiler'),
    @('PowerShell', "cmd /c `"call ```"${dollar}vcvars```" >nul && cmake --build build/windows-profiler`""),
    # A text that another shell runs, with the names only inside its own quotes, its searches and its messages.
    @('Any', 'docker exec box bash -lc "cd /work && python3 scripts/dev.py sanitize"'),
    @('Any', "bash -c 'git commit -m `"docs: say it; ctest is refused`"'"),
    @('Any', 'bash -c "git log --oneline | grep ctest"'),
    @('Any', "powershell -NoProfile -Command `"Get-Process | Where-Object { `$_.Name -match 'ninja|cl|ctest' }`""),
    @('Any', 'bash tools/run.sh ctest'),
    @('Any', 'echo "ctest" | bash tools/run.sh'),
    @('Any', 'echo "ctest" || bash'),
    @('Any', "git log --oneline | grep `"ctest`"`nbash"),
    @('Bash', 'grep -rn a\|ctest docs'),
    @('PowerShell', "iex `"'ctest' | Out-Null`""),
    @('Any', 'docker exec box cmake --build --preset linux-fuzz'),
    @('Any', 'docker exec box ls -l /work/build/linux-dev/Engine/Core/Tests/nexum_core_tests'),
    @('Any', 'wsl -d Ubuntu -- which ctest'),
    @('Any', 'git ls-files docs | xargs grep -l ctest'),
    @('Any', 'find build -name ctest'),
    @('Any', 'docker compose -f tests/integration/openmu/compose.yaml exec openmu ls'),
    # A text that names a shell with one of them inside, which no shell runs.
    @('Any', "git commit -m `"feat(0010): see the ctest of bash -c 'ctest'; ctest`""),
    @('Any', "grep -rn `"bash -c 'ctest'`" docs"),
    @('Any', 'echo "bash -c; ctest" | tee notes.txt'),
    @('Any', "echo `"${dollar}(git log --oneline --grep ctest)`""),
    @('Any', "echo 'the text ${dollar}(ctest) runs nothing'"),
    @('Bash', "cat <<'EOF'`n${dollar}(ctest)`nEOF"),
    @('Bash', "echo `"\${dollar}(ctest) and \``ctest\```""),
    @('PowerShell', "echo `"```${dollar}(ctest)`"")
)

# The folder of the profiler has no command in the script, so the refusal says the one of the guide, and the tests of the
# usual build apart (P-0080).
$profilerRuns = @(
    @('ctest --test-dir build/windows-profiler --output-on-failure -L debug', 'build/windows-profiler', 'one --label debug'),
    @('ctest --test-dir build/profiler', 'build/profiler', 'test'),
    @('./build/windows-profiler/Engine/Debug/Tests/nexum_debug_tests.exe', 'build/windows-profiler', 'one nexum_debug_tests'),
    @('cd build/windows-profiler && cmake --build .', 'build/windows-profiler', 'test'),
    @('bash -c "cd build/windows-profiler && ctest"', 'build/windows-profiler', 'test')
)

function Get-ToolsOf([string] $Name) {
    if ($Name -eq 'Any') { return @('Bash', 'PowerShell') }
    return @($Name)
}

$directCount = 0
foreach ($case in $directRuns) {
    foreach ($tool in (Get-ToolsOf $case[0])) {
        $directCount++
        $reason = Get-DirectRunViolation -Command $case[1] -Tool $tool
        if (-not $reason -or -not $reason.Contains("Run: $($case[2]) (")) {
            Write-Output "FAIL ($tool, should be refused with '$($case[2])'): $($case[1]) -> $reason"
            $failures++
        }
    }
}
foreach ($case in $profilerRuns) {
    foreach ($tool in @('Bash', 'PowerShell')) {
        $directCount++
        $reason = Get-DirectRunViolation -Command $case[0] -Tool $tool
        $right = "cmake --build $($case[1])"
        $saysBoth = $reason -and $reason.Contains("Run: $right (") -and $reason.EndsWith("py scripts/dev.py $($case[2]).")
        if (-not $saysBoth -or (Get-DirectRunViolation -Command $right -Tool $tool)) {
            Write-Output "FAIL ($tool, should be refused with '$right', which passes): $($case[0]) -> $reason"
            $failures++
        }
    }
}
$allowedInBoth = @($allowed | ForEach-Object { , @('Any', $_) })
foreach ($case in ($notDirectRuns + $allowedInBoth)) {
    foreach ($tool in (Get-ToolsOf $case[0])) {
        $directCount++
        $reason = Get-DirectRunViolation -Command $case[1] -Tool $tool
        if ($reason) {
            Write-Output "FAIL ($tool, should not be a direct run): $($case[1]) -> $reason"
            $failures++
        }
    }
}

# The real script, with the tool that Claude Code names: the same text runs a program in Bash and is only a text in
# PowerShell.
$ErrorActionPreference = 'Continue'
$hook = Join-Path $PSScriptRoot '..\..\.claude\hooks\guard-bash.ps1'
foreach ($case in @(@('Bash', 2), @('PowerShell', 0))) {
    $directCount++
    $payload = @{ tool_name = $case[0]; tool_input = @{ command = "`"$tests/muonline_tests.exe`"" } } | ConvertTo-Json -Compress
    $shown = $payload | powershell -NoProfile -ExecutionPolicy Bypass -File $hook 2>&1 | Out-String
    if ($LASTEXITCODE -ne $case[1] -or ($case[1] -eq 2) -ne $shown.Contains('Blocked by .claude/hooks/guard-bash.ps1')) {
        Write-Output "FAIL (the real script, $($case[0])): exit $LASTEXITCODE, $shown"
        $failures++
    }
}

# The lock rule reads the command as its tool does: in PowerShell, the \ before a quote ends the text.
# What the guard cannot read is refused: too many commands inside one another, and a guard without command-text.ps1.
$deep = 'git status'
foreach ($level in 1..10) { $deep = "echo `"${dollar}($deep)`"" }
$alone = Join-Path ([IO.Path]::GetTempPath()) ([IO.Path]::GetRandomFileName())
New-Item -ItemType Directory -Path $alone | Out-Null
try {
    Copy-Item -LiteralPath $hook -Destination $alone
    foreach ($case in @(@($hook, 'PowerShell', 'Get-ChildItem "C:\Nexum\"; bash -lc "echo x > AGENTS.md"', 'Protected files'),
            @($hook, 'Bash', $deep, 'could not be understood'),
            @((Join-Path $alone 'guard-bash.ps1'), 'Bash', 'git status', 'command-text.ps1 could not be loaded'))) {
        $directCount++
        $payload = @{ tool_name = $case[1]; tool_input = @{ command = $case[2] } } | ConvertTo-Json -Compress
        $shown = $payload | powershell -NoProfile -ExecutionPolicy Bypass -File $case[0] 2>&1 | Out-String
        if ($LASTEXITCODE -ne 2 -or -not ($shown -replace '\s+', ' ').Contains($case[3])) {
            Write-Output "FAIL (the real script, should say '$($case[3])'): exit $LASTEXITCODE, $shown"
            $failures++
        }
    }
}
finally {
    Remove-Item -LiteralPath $alone -Recurse -Force
}

$total = $blocked.Count + $allowed.Count + 1 + $blockedOnMain.Count + $allowedOnMain.Count + $directCount
Write-Output "guard-bash tests: $($total - $failures) of $total passed."
if ($failures -gt 0) { exit 1 }
exit 0
