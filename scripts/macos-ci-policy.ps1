# The caller supplies GitHub REST job and check annotation records.
function Test-MacosRunnerCapacityFailure {
    param([Parameter(Mandatory)]$Job, [Parameter(Mandatory)][AllowEmptyCollection()][object[]]$Annotations)

    # A missing property is not evidence that no runner was allocated.
    if ($Job.status -cne 'completed' -or $Job.conclusion -cne 'cancelled' -or
        $null -eq $Job.runner_id -or $Job.runner_id -ne 0 -or
        $null -eq $Job.runner_name -or $Job.runner_name -cne '' -or
        $null -eq $Job.steps -or @($Job.steps).Count -ne 0) {
        return $false
    }

    $acquisitionFailure = @($Annotations | Where-Object {
        $_.annotation_level -ceq 'failure' -and
        $_.message -ceq 'The job was not acquired by Runner of type hosted even after multiple attempts'
    })
    $capacityNotice = @($Annotations | Where-Object {
        $_.annotation_level -ceq 'notice' -and
        $_.message -ceq 'Due to capacity constraints, jobs targeting macOS arm64 runners may experience longer queue times.'
    })
    # Treat any unfamiliar annotation, including a cancellation notice, as
    # ambiguous evidence rather than assuming it is another capacity failure.
    $otherAnnotations = @($Annotations | Where-Object {
        -not (
            ($_.annotation_level -ceq 'failure' -and
             $_.message -ceq 'The job was not acquired by Runner of type hosted even after multiple attempts') -or
            ($_.annotation_level -ceq 'notice' -and
             $_.message -ceq 'Due to capacity constraints, jobs targeting macOS arm64 runners may experience longer queue times.')
        )
    })
    return ($acquisitionFailure.Count -gt 0 -and $capacityNotice.Count -gt 0 -and $otherAnnotations.Count -eq 0)
}

function Get-MacosRunnerCapacityDecision {
    param(
        [Parameter(Mandatory)][ValidateSet('macos-primary', 'macos-retry')][string]$JobName,
        [Parameter(Mandatory)][string]$Repository,
        [Parameter(Mandatory)][long]$RunId,
        [Parameter(Mandatory)][int]$Attempt
    )

    if ($RunId -le 0 -or $Attempt -le 0 -or $Repository -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$') {
        throw 'Invalid GitHub run or repository identity.'
    }
    $response = gh api --paginate --slurp "repos/$Repository/actions/runs/$RunId/attempts/$Attempt/jobs?per_page=100"
    if ($LASTEXITCODE -ne 0) { throw 'Could not retrieve workflow jobs.' }
    $pages = ($response -join "`n") | ConvertFrom-Json -NoEnumerate
    $matches = @(
        foreach ($page in $pages) {
            $page.jobs | Where-Object { $_.name -ceq $JobName }
        }
    )
    if ($matches.Count -ne 1) { throw 'Expected exactly one current attempt job.' }
    $job = $matches[0]
    if ($job.run_id -ne $RunId -or $job.run_attempt -ne $Attempt -or
        $job.id -le 0 -or @($job.labels).Count -ne 1 -or $job.labels[0] -cne 'macos-15') {
        throw 'Unexpected job identity or runner label.'
    }
    $response = gh api --paginate --slurp "repos/$Repository/check-runs/$($job.id)/annotations?per_page=100"
    if ($LASTEXITCODE -ne 0) { throw 'Could not retrieve check annotations.' }
    $pages = ($response -join "`n") | ConvertFrom-Json -NoEnumerate
    $annotations = @(foreach ($page in $pages) { $page })
    return (Test-MacosRunnerCapacityFailure -Job $job -Annotations $annotations)
}

function Get-MacosAcceptance {
    param(
        [string]$Primary, [string]$PrimaryClassifier, [string]$PrimaryCapacity,
        [string]$Retry, [string]$RetryClassifier, [string]$RetryCapacity, [string]$Intel
    )

    if ($Primary -ceq 'success' -and $PrimaryClassifier -ceq 'skipped' -and
        $Retry -ceq 'skipped' -and $RetryClassifier -ceq 'skipped' -and $Intel -ceq 'skipped') {
        return 'arm64-primary'
    }
    # The workflow dependency context can be abandoned even when the REST
    # conclusion is cancelled. Only successful classifiers establish capacity.
    $allocationCancellationResults = @('cancelled', 'abandoned')
    if ($allocationCancellationResults -cnotcontains $Primary -or
        $PrimaryClassifier -cne 'success' -or $PrimaryCapacity -cne 'true') {
        return 'failure'
    }
    if ($Retry -ceq 'success' -and $RetryClassifier -ceq 'skipped' -and $Intel -ceq 'skipped') {
        return 'arm64-retry'
    }
    if ($allocationCancellationResults -ccontains $Retry -and
        $RetryClassifier -ceq 'success' -and $RetryCapacity -ceq 'true' -and
        $Intel -ceq 'success') {
        return 'intel-fallback'
    }
    return 'failure'
}
