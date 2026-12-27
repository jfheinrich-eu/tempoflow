[CmdletBinding()]
param(
    [AllowEmptyString()]
    [string] $BaseSha,

    [AllowEmptyString()]
    [string] $PrHeadSha,

    [Parameter(Mandatory)]
    [ValidateNotNullOrEmpty()]
    [string] $EventSha
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$commits = [System.Collections.Generic.List[string]]::new()

if ([string]::IsNullOrWhiteSpace($BaseSha)) {
    $commits.Add($EventSha)
}
else {
    if ([string]::IsNullOrWhiteSpace($PrHeadSha)) {
        throw 'PR_HEAD_SHA is required when BASE_SHA is set.'
    }

    $range = "$BaseSha..$PrHeadSha"
    $commitLines = @(git rev-list --parents $range)
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to enumerate commits in range $range."
    }

    if ($commitLines.Count -eq 0) {
        throw "No commits were found in range $range."
    }

    foreach ($line in $commitLines) {
        $parts = @($line -split '\s+' | Where-Object { $_.Length -gt 0 })
        if ($parts.Count -lt 1) {
            throw "Git returned an invalid commit record for range $range."
        }

        if ($parts.Count -gt 2) {
            Write-Output "Skipping merge commit $($parts[0])"
            continue
        }

        $commits.Add($parts[0])
    }

    if ($commits.Count -eq 0) {
        Write-Output 'No non-merge commits to validate; all commits in the range are merge commits.'
        exit 0
    }
}

foreach ($commit in $commits) {
    $message = (git show --no-patch --format=%B $commit) -join "`n"
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to read commit message for $commit."
    }

    Write-Output "Validating commit $commit"
    & (Join-Path $PSScriptRoot 'validate-commit-message.ps1') -MessageText $message
}
