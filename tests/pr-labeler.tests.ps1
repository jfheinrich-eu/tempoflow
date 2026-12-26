# Exercise the exact inline resolver without GitHub credentials or network access.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$workflow = Get-Content -LiteralPath (Join-Path $root '.github/workflows/pr-labeler.yml') -Raw
$block = [regex]::Match($workflow, '(?m)^        run: \|\r?\n(?<body>(?:^ {10}[^\r\n]*\r?\n|^\r?\n)+)')
if (-not $block.Success) { throw 'Could not locate the labeler resolver.' }
$resolver = [scriptblock]::Create(($block.Groups['body'].Value -replace '(?m)^ {10}', ''))

$eventPath = New-TemporaryFile
$outputPath = New-TemporaryFile
$variables = @('GITHUB_EVENT_PATH', 'GITHUB_OUTPUT', 'GITHUB_REPOSITORY', 'GITHUB_EVENT_NAME')
$saved = @{}
foreach ($name in $variables) { $saved[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }

function gh {
    $script:apiCalls++
    if (($args -join ' ') -ne $script:expectedCommand) {
        throw 'Unexpected GitHub API call in labeler resolver.'
    }
    $global:LASTEXITCODE = $script:apiExitCode
    $script:apiResponse
}

function New-PullRequest([int]$number, [long]$sourceId, [string]$sha, [string]$state = 'open',
                         [long]$baseId = 100, [string]$branch = 'feature/test') {
    @{
        number = $number
        state = $state
        base = @{ repo = @{ id = $baseId } }
        head = @{ repo = @{ id = $sourceId }; ref = $branch; sha = $sha }
    }
}

function Test-Resolver([string]$name, [string]$eventName, [hashtable]$payload,
                       [string]$command, [string]$response, [string[]]$expected,
                       [bool]$shouldThrow = $false, [int]$exitCode = 0) {
    $script:expectedCommand = $command
    $script:apiResponse = $response
    $script:apiExitCode = $exitCode
    $script:apiCalls = 0
    $env:GITHUB_EVENT_NAME = $eventName
    $payload | ConvertTo-Json -Depth 15 | Set-Content -LiteralPath $eventPath.FullName
    Clear-Content -LiteralPath $outputPath.FullName
    $failed = $false
    try { & $resolver | Out-Null }
    catch {
        if (-not $shouldThrow) { throw }
        $failed = $true
    }
    if ($failed -ne $shouldThrow) { throw "$name did not produce the expected error status." }
    $actual = @(Get-Content -LiteralPath $outputPath.FullName)
    if (($actual -join "`n") -cne ($expected -join "`n")) { throw "$name produced unexpected output." }
    $expectedCalls = if ($command) { 1 } else { 0 }
    if ($script:apiCalls -ne $expectedCalls) { throw "$name performed an unexpected API request." }
    Write-Output "PASS: $name"
}

try {
    $env:GITHUB_EVENT_PATH = $eventPath.FullName
    $env:GITHUB_OUTPUT = $outputPath.FullName
    $env:GITHUB_REPOSITORY = 'example/tempo'
    $sha = 'a' * 40
    $staleSha = 'b' * 40
    $runEvent = @{
        repository = @{ id = 100 }
        workflow_run = @{
            event = 'pull_request'
            repository = @{ id = 100 }
            head_repository = @{ id = 200; owner = @{ login = 'fork-owner' } }
            head_branch = 'feature/test'
            head_sha = $sha
            pull_requests = @()
        }
    }
    $query = 'api --method GET --paginate --slurp repos/example/tempo/pulls -f state=open -f head=fork-owner:feature/test -f per_page=100'
    $pages = @(
        ,@((New-PullRequest 42 200 $sha), (New-PullRequest 43 200 $staleSha),
           (New-PullRequest 44 201 $sha), (New-PullRequest 45 200 $sha 'closed'))
        ,@((New-PullRequest 46 200 $sha 'open' 999), (New-PullRequest 47 200 $sha 'open' 100 'other'),
           (New-PullRequest 48 200 $sha), (New-PullRequest 42 200 $sha))
    )
    $response = ConvertTo-Json -InputObject $pages -Depth 15 -Compress
    Test-Resolver 'fork without embedded PRs; paginated, exact identity match' 'workflow_run' $runEvent $query $response @('pr_numbers<<PR_NUMBERS_EOF', '42', '48', 'PR_NUMBERS_EOF')
    $runEvent.workflow_run.head_repository = @{ id = 100; owner = @{ login = 'example' } }
    $sameRepoQuery = $query.Replace('fork-owner:', 'example:')
    $sameRepoResponse = ConvertTo-Json -InputObject @(,@((New-PullRequest 49 100 $sha))) -Depth 15 -Compress
    Test-Resolver 'same repository PR' 'workflow_run' $runEvent $sameRepoQuery $sameRepoResponse @('pr_numbers<<PR_NUMBERS_EOF', '49', 'PR_NUMBERS_EOF')
    Test-Resolver 'stale run' 'workflow_run' $runEvent $sameRepoQuery $response @()
    Test-Resolver 'API error' 'workflow_run' $runEvent $sameRepoQuery '' @() $true 1
    $runEvent.workflow_run.event = 'workflow_dispatch'
    Test-Resolver 'unrelated workflow event' 'workflow_run' $runEvent '' '' @()
    $runEvent.workflow_run.event = 'pull_request'
    $runEvent.workflow_run.repository.id = 999
    Test-Resolver 'unrelated workflow repository' 'workflow_run' $runEvent '' '' @()
    $runEvent.workflow_run.repository.id = 100
    $runEvent.workflow_run.head_sha = 'invalid'
    Test-Resolver 'invalid head SHA' 'workflow_run' $runEvent '' '' @()
    $manual = @{ repository = @{ id = 100 }; inputs = @{ pr_number = '42' } }
    $manualQuery = 'api repos/example/tempo/pulls/42'
    $manualResponse = New-PullRequest 42 200 $sha | ConvertTo-Json -Depth 15 -Compress
    Test-Resolver 'manual open PR' 'workflow_dispatch' $manual $manualQuery $manualResponse @('pr_numbers<<PR_NUMBERS_EOF', '42', 'PR_NUMBERS_EOF')
    $closed = New-PullRequest 42 200 $sha 'closed' | ConvertTo-Json -Depth 15 -Compress
    Test-Resolver 'manual closed PR' 'workflow_dispatch' $manual $manualQuery $closed @() $true
    $manual.inputs.pr_number = '42; echo invalid'
    Test-Resolver 'manual invalid number' 'workflow_dispatch' $manual '' '' @() $true
} finally {
    foreach ($name in $variables) { [Environment]::SetEnvironmentVariable($name, $saved[$name], 'Process') }
    Remove-Item -LiteralPath $eventPath.FullName, $outputPath.FullName -Force
}
