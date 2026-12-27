$ErrorActionPreference = 'Stop'
. (Join-Path (Split-Path -Parent $PSScriptRoot) 'scripts/macos-ci-policy.ps1')

function Assert-Equal($Actual, $Expected, [string]$Name) {
    if ($Actual -cne $Expected) {
        throw "$Name failed: expected '$Expected', got '$Actual'."
    }
    Write-Output "PASS: $Name"
}

function New-CapacityJob {
    @{
        id = 42; run_id = 123; run_attempt = 1; name = 'macos-primary'
        labels = @('macos-15'); status = 'completed'; conclusion = 'cancelled'
        runner_id = 0; runner_name = ''; steps = @()
    }
}
$annotations = @(
    @{ annotation_level = 'failure'; message = 'The job was not acquired by Runner of type hosted even after multiple attempts' }
    @{ annotation_level = 'notice'; message = 'Due to capacity constraints, jobs targeting macOS arm64 runners may experience longer queue times.' }
)

Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) $annotations) $true 'confirmed capacity failure'
foreach ($case in @(
    @{ field = 'conclusion'; value = 'failure'; name = 'build failure' }
    @{ field = 'status'; value = 'in_progress'; name = 'not completed' }
    @{ field = 'runner_id'; value = 999; name = 'runner allocated' }
    @{ field = 'runner_id'; value = $null; name = 'runner ID absent' }
    @{ field = 'runner_name'; value = 'GitHub Actions'; name = 'runner assigned' }
    @{ field = 'runner_name'; value = $null; name = 'runner name absent' }
    @{ field = 'steps'; value = $null; name = 'steps missing' }
    @{ field = 'steps'; value = @(@{ name = 'Configure' }); name = 'build steps present' }
)) {
    $job = New-CapacityJob
    $job[$case.field] = $case.value
    Assert-Equal (Test-MacosRunnerCapacityFailure $job $annotations) $false $case.name
}
Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) @()) $false 'no evidence'
Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) @($annotations[0])) $false 'no capacity notice'
Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) @($annotations[1])) $false 'notice alone'
Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) @($annotations + @{ annotation_level = 'failure'; message = 'Manually cancelled' })) $false 'additional unexplained failure'

$skipped = 'skipped'
$cancelled = 'cancelled'
$success = 'success'
$failure = 'failure'
Assert-Equal (Get-MacosAcceptance $success $skipped '' $skipped $skipped '' $skipped) 'arm64-primary' 'primary passes'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'true' $success $skipped '' $skipped) 'arm64-retry' 'retry passes'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'true' $cancelled $success 'true' $success) 'intel-fallback' 'Intel fallback passes'
Assert-Equal (Get-MacosAcceptance $failure $skipped '' $skipped $skipped '' $skipped) 'failure' 'primary compiler failure'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'false' $success $skipped '' $skipped) 'failure' 'unconfirmed primary failure'
Assert-Equal (Get-MacosAcceptance $cancelled $failure 'true' $success $skipped '' $skipped) 'failure' 'classifier API failure'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'true' $failure $skipped '' $success) 'failure' 'retry compiler failure not masked'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'true' $cancelled $success 'false' $success) 'failure' 'unconfirmed retry failure'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'true' $cancelled $success 'true' $failure) 'failure' 'Intel build failure'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'true' $cancelled $success 'true' $skipped) 'failure' 'fallback skipped'
Assert-Equal (Get-MacosAcceptance $skipped $skipped '' $skipped $skipped '' $skipped) 'failure' 'all skipped'
Assert-Equal (Get-MacosAcceptance $success $skipped '' $skipped $skipped '' $success) 'failure' 'inconsistent extra attempt'

# Exercise the exact API resolver without credentials or network.
$script:jobFixture = New-CapacityJob
$script:mockApiError = $false
$script:apiCalls = 0
function gh {
    $script:apiCalls++
    $global:LASTEXITCODE = 0
    switch ($args[-1]) {
        'repos/example/tempo/actions/runs/123/attempts/1/jobs?per_page=100' {
            ConvertTo-Json -InputObject @(@{ jobs = @($script:jobFixture) }) -Depth 10 -Compress
        }
        'repos/example/tempo/check-runs/42/annotations?per_page=100' {
            if ($script:mockApiError) { $global:LASTEXITCODE = 1; return }
            ConvertTo-Json -InputObject @(,$annotations) -Depth 10 -Compress
        }
        default { throw 'Unexpected API endpoint.' }
    }
}
function Assert-Throws([scriptblock]$Body, [string]$Name, [string]$ExpectedMessage) {
    try { & $Body | Out-Null }
    catch {
        if ($_.Exception.Message -cne $ExpectedMessage) { throw }
        Write-Output "PASS: $Name"
        return
    }
    throw "$Name did not fail closed."
}
Assert-Equal (Get-MacosRunnerCapacityDecision macos-primary example/tempo 123 1) $true 'API resolver positive path'
Assert-Equal $script:apiCalls 2 'two exact API endpoints'
$script:jobFixture.run_attempt = 2
Assert-Throws { Get-MacosRunnerCapacityDecision macos-primary example/tempo 123 1 } 'wrong attempt rejected' 'Unexpected job identity or runner label.'
$script:jobFixture.run_attempt = 1
$script:jobFixture.labels = @('macos-15-intel')
Assert-Throws { Get-MacosRunnerCapacityDecision macos-primary example/tempo 123 1 } 'wrong pool rejected' 'Unexpected job identity or runner label.'
$script:jobFixture.labels = @('macos-15')
$script:mockApiError = $true
Assert-Throws { Get-MacosRunnerCapacityDecision macos-primary example/tempo 123 1 } 'API error rejected' 'Could not retrieve check annotations.'
