[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$validator = Join-Path $PSScriptRoot '..\scripts\validate-commit-message.ps1'
$rangeValidator = Join-Path $PSScriptRoot '..\scripts\validate-commit-range.ps1'
$shell = (Get-Process -Id $PID).Path

$cases = @(
    @{
        Name = 'accepts a conventional commit with sign-off'
        Valid = $true
        Message = "build: require clang tooling`n`nSigned-off-by: Jane Doe <jane@example.com>"
    },
    @{
        Name = 'accepts a breaking commit with both markers'
        Valid = $true
        Message = "feat(api)!: replace the preset contract`n`nBREAKING CHANGE: Consumers must migrate to version 2.`n`nSigned-off-by: Jane Doe <jane@example.com>"
    },
    @{
        Name = 'rejects a non-conventional subject'
        Valid = $false
        Message = "Require clang tooling`n`nSigned-off-by: Jane Doe <jane@example.com>"
    },
    @{
        Name = 'rejects a missing sign-off'
        Valid = $false
        Message = 'build: require clang tooling'
    },
    @{
        Name = 'rejects a breaking marker without a footer'
        Valid = $false
        Message = "feat!: replace the preset contract`n`nSigned-off-by: Jane Doe <jane@example.com>"
    },
    @{
        Name = 'rejects a breaking footer without a marker'
        Valid = $false
        Message = "feat: replace the preset contract`n`nBREAKING CHANGE: Consumers must migrate to version 2.`n`nSigned-off-by: Jane Doe <jane@example.com>"
    }
)

$failures = [System.Collections.Generic.List[string]]::new()

foreach ($case in $cases) {
    & $shell -NoLogo -NoProfile -ExecutionPolicy Bypass -File $validator -MessageText $case.Message *> $null
    $accepted = $LASTEXITCODE -eq 0

    if ($accepted -ne $case.Valid) {
        $failures.Add($case.Name)
    }
}

if ($failures.Count -gt 0) {
    throw "Commit message policy test failures: $($failures -join ', ')"
}

$fixtureDirectory = Join-Path ([System.IO.Path]::GetTempPath()) "tempoflow-commit-policy-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $fixtureDirectory | Out-Null

function Invoke-GitFixture {
    param([string[]] $Arguments)

    $output = & git -C $fixtureDirectory @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Git fixture command failed: git $($Arguments -join ' ')"
    }

    return ($output | Select-Object -Last 1)
}

function Test-CommitRange {
    param(
        [string] $Base,
        [string] $Head
    )

    Push-Location $fixtureDirectory
    try {
        & $shell -NoLogo -NoProfile -ExecutionPolicy Bypass -File $rangeValidator `
            -BaseSha $Base -PrHeadSha $Head -EventSha $Head *> $null
        return ($LASTEXITCODE -eq 0)
    }
    finally {
        Pop-Location
    }
}

try {
    Invoke-GitFixture @('init', '--quiet')
    Invoke-GitFixture @('config', 'user.name', 'Policy Test')
    Invoke-GitFixture @('config', 'user.email', 'policy-test@example.com')
    Invoke-GitFixture @('commit', '--allow-empty', '--quiet', '-m', 'docs: create policy fixture', '-m', 'Signed-off-by: Policy Test <policy-test@example.com>')

    $base = Invoke-GitFixture @('rev-parse', 'HEAD')
    $tree = Invoke-GitFixture @('rev-parse', "$base^{tree}")
    $parentA = Invoke-GitFixture @('commit-tree', $tree, '-p', $base, '-m', 'docs: fixture parent A')
    $parentB = Invoke-GitFixture @('commit-tree', $tree, '-p', $base, '-m', 'docs: fixture parent B')
    $mergeBase = Invoke-GitFixture @('commit-tree', $tree, '-p', $parentA, '-p', $parentB, '-m', 'Merge fixture base')
    $mergeHead = Invoke-GitFixture @('commit-tree', $tree, '-p', $parentA, '-p', $parentB, '-m', "Merge branch 'main' into fixture")

    if (-not (Test-CommitRange -Base $mergeBase -Head $mergeHead)) {
        $failures.Add('skips a range containing only merge commits')
    }

    $validHead = Invoke-GitFixture @('commit-tree', $tree, '-p', $mergeBase, '-m', 'docs: validate regular commits', '-m', 'Signed-off-by: Policy Test <policy-test@example.com>')
    if (-not (Test-CommitRange -Base $mergeBase -Head $validHead)) {
        $failures.Add('validates regular commits in the pull request range')
    }

    $invalidHead = Invoke-GitFixture @('commit-tree', $tree, '-p', $mergeBase, '-m', 'Invalid commit message')
    if (Test-CommitRange -Base $mergeBase -Head $invalidHead) {
        $failures.Add('rejects invalid regular commits in the pull request range')
    }
}
finally {
    Remove-Item -LiteralPath $fixtureDirectory -Recurse -Force
}

if ($failures.Count -gt 0) {
    throw "Commit message policy test failures: $($failures -join ', ')"
}

Write-Output "Commit message policy tests passed: $($cases.Count + 3) cases."
exit 0
