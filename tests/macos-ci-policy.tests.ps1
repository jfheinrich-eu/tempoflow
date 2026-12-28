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
    @{ field = 'conclusion'; value = 'abandoned'; name = 'undocumented REST conclusion rejected' }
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
Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) @(@{ annotation_level = 'notice'; message = 'Manually cancelled' })) $false 'manual cancellation without capacity evidence'
Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) @($annotations + @{ annotation_level = 'notice'; message = 'Manually cancelled' })) $false 'ambiguous additional cancellation notice'
Assert-Equal (Test-MacosRunnerCapacityFailure (New-CapacityJob) @($annotations + @{ annotation_level = 'warning'; message = 'Unrecognized warning' })) $false 'ambiguous additional warning'

$skipped = 'skipped'
$cancelled = 'cancelled'
$abandoned = 'abandoned'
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
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' $success $skipped '' $skipped) 'arm64-retry' 'abandoned primary with proven capacity and successful retry'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' $abandoned $success 'true' $success) 'intel-fallback' 'both abandoned with proven capacity and Intel success'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' $cancelled $success 'true' $success) 'intel-fallback' 'abandoned primary and cancelled retry'
Assert-Equal (Get-MacosAcceptance $cancelled $success 'true' $abandoned $success 'true' $success) 'intel-fallback' 'cancelled primary and abandoned retry'
Assert-Equal (Get-MacosAcceptance $abandoned $skipped '' $skipped $skipped '' $skipped) 'failure' 'observed live skipped classifier fails closed'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'false' $success $skipped '' $skipped) 'failure' 'abandoned primary without capacity evidence'
Assert-Equal (Get-MacosAcceptance $abandoned $failure 'true' $success $skipped '' $skipped) 'failure' 'abandoned primary classifier failure'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' $abandoned $success 'false' $success) 'failure' 'abandoned retry without capacity evidence'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' $abandoned $skipped 'true' $success) 'failure' 'abandoned retry classifier skipped'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' $abandoned $success 'true' $failure) 'failure' 'abandoned paths do not mask Intel failure'
Assert-Equal (Get-MacosAcceptance 'unknown' $success 'true' $success $skipped '' $skipped) 'failure' 'unknown primary context fails closed'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' 'unknown' $success 'true' $success) 'failure' 'unknown retry context fails closed'
Assert-Equal (Get-MacosAcceptance $failure $success 'true' $success $skipped '' $skipped) 'failure' 'compiler failure with inconsistent capacity output'
Assert-Equal (Get-MacosAcceptance $abandoned $success 'true' $failure $success 'true' $success) 'failure' 'retry failure with inconsistent capacity output'

# Guard the actual workflow wiring against the observed skipped-classifier
# regression. This checks source conditions, not GitHub scheduler execution.
$workflowPath = Join-Path (Split-Path -Parent $PSScriptRoot) '.github/workflows/ci.yml'
$workflow = Get-Content -LiteralPath $workflowPath -Raw
$conditions = [ordered]@{
    'classify-macos-primary' = 'always() && (needs.macos-primary.result == ''cancelled'' || needs.macos-primary.result == ''abandoned'')'
    'macos-retry' = 'always() && (needs.macos-primary.result == ''cancelled'' || needs.macos-primary.result == ''abandoned'') && needs.classify-macos-primary.result == ''success'' && needs.classify-macos-primary.outputs.capacity == ''true'''
    'classify-macos-retry' = 'always() && (needs.macos-retry.result == ''cancelled'' || needs.macos-retry.result == ''abandoned'')'
    'macos-intel' = 'always() && (needs.macos-primary.result == ''cancelled'' || needs.macos-primary.result == ''abandoned'') && needs.classify-macos-primary.result == ''success'' && needs.classify-macos-primary.outputs.capacity == ''true'' && (needs.macos-retry.result == ''cancelled'' || needs.macos-retry.result == ''abandoned'') && needs.classify-macos-retry.result == ''success'' && needs.classify-macos-retry.outputs.capacity == ''true'''
    'macos-universal-acceptance' = 'always()'
}
foreach ($name in $conditions.Keys) {
    $jobPattern = '(?ms)^  ' + [regex]::Escape($name) + ':\r?\n(.*?)(?=^  \S[^\r\n]*:\r?$|\z)'
    $jobMatch = [regex]::Match($workflow, $jobPattern)
    $conditionMatch = [regex]::Match($jobMatch.Groups[1].Value, '(?m)^    if: \$\{\{ (.*?) \}\}\r?$')
    Assert-Equal $conditionMatch.Groups[1].Value $conditions[$name] "$name scheduling condition"
}

# The workflow may select Debug only through manual dispatch. Every attempt
# must use the same validated choice, and Debug must not replace the required
# Release acceptance check used by bot approval.
$configurationInput = '${{ inputs.macos_configuration || ''Release'' }}'
Assert-Equal ([regex]::Matches($workflow, '(?m)^          configuration: ' + [regex]::Escape($configurationInput) + '\r?$').Count) 3 'all macOS attempts receive the same configuration'
Assert-Equal ([regex]::Matches($workflow, '(?m)^          MACOS_CONFIGURATION: ' + [regex]::Escape($configurationInput) + '\r?$').Count) 1 'acceptance uses the selected configuration'
$acceptanceName = '${{ inputs.macos_configuration == ''Debug'' && ''macos-universal-debug-acceptance'' || ''macos-universal-acceptance'' }}'
Assert-Equal ([regex]::Matches($workflow, '(?m)^    name: ' + [regex]::Escape($acceptanceName) + '\r?$').Count) 1 'Debug has a distinct acceptance check'
Assert-Equal ([regex]::Matches($workflow, '(?m)^        default: Release\r?$').Count) 1 'manual dispatch defaults to Release'
Assert-Equal ([regex]::Matches($workflow, '(?m)^        type: choice\r?$').Count) 1 'manual configuration is a choice'

$root = Split-Path -Parent $PSScriptRoot
$presets = Get-Content -LiteralPath (Join-Path $root 'CMakePresets.json') -Raw | ConvertFrom-Json
foreach ($configuration in @('Release', 'Debug')) {
    $presetName = 'macos-universal-' + $configuration.ToLowerInvariant()
    $configurePreset = @($presets.configurePresets | Where-Object name -CEQ $presetName)
    $buildPreset = @($presets.buildPresets | Where-Object name -CEQ $presetName)
    $testPreset = @($presets.testPresets | Where-Object name -CEQ $presetName)
    Assert-Equal $configurePreset.Count 1 "$configuration configure preset exists"
    Assert-Equal $configurePreset[0].binaryDir ('${sourceDir}/build/' + $presetName) "$configuration build directory"
    Assert-Equal $buildPreset[0].configuration $configuration "$configuration build preset configuration"
    Assert-Equal $testPreset[0].configuration $configuration "$configuration test preset configuration"
    Assert-Equal $configurePreset[0].cacheVariables.CMAKE_OSX_ARCHITECTURES 'arm64;x86_64' "$configuration Universal architectures"
}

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

# The expected mock API failure must not leak into the CI shell exit code.
# Reaching this point means every assertion passed.
$global:LASTEXITCODE = 0
