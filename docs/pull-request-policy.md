# Pull Request Approval Policy

Changes to `main` require at least one approving review from a code owner. A pull-request author cannot satisfy that requirement with their own review.

## Temporary single-maintainer operation

While `jfheinrich` is the only human maintainer, `jfheinrich-bot` provides a formal approval for eligible pull requests. This approval does not replace engineering review. Copilot review, CI, commit-policy validation, and CodeQL remain separate controls.

The bot approval workflow accepts a pull request only when all of these conditions are true:

- the author is `jfheinrich`;
- the pull request is not a draft;
- the source branch belongs to this repository, not a fork;
- the evaluated commit is still the current pull-request head;
- `windows-build-and-test`, `macos-universal-acceptance`, `validate`, and `Analyze C++` completed successfully;
- `jfheinrich-bot` has not already approved the same head commit.

The workflow does not check out or execute pull-request code. It runs from the default branch after the required workflows complete.

## Bot credentials

Create a fine-grained personal access token while signed in as `jfheinrich-bot`. Limit repository access to `jfheinrich-eu/tempoflow` and grant only `Pull requests: Read and write`. Choose a short expiration and rotate the token before it expires.

Store the token as a repository Actions secret. Do not paste it into an issue, pull request, commit, workflow, or chat message.

```powershell
gh secret set BOT_REVIEW_TOKEN --repo jfheinrich-eu/tempoflow
```

The command requests the token interactively without storing it in the shell history.

## Main branch rules

The `main-merge-required` ruleset must enforce:

- one approving review;
- code-owner review;
- dismissal of stale approvals after new commits;
- approval of the most recent push by someone other than its author;
- no permanent administrator bypass.

Do not enable these final restrictions until `BOT_REVIEW_TOKEN` is configured and the approval workflow is present on the default branch. The first pull request that introduces the workflow requires a manual bootstrap merge because `workflow_run` workflows execute only when their definition exists on the default branch.

## Automatic path labels

The pull request labeler is triggered after the existing Commit policy
workflow completes for a pull request (regardless of its conclusion).
This replaces the blocked `pull_request_target` trigger in public
repositories. See [GitHub's event security policy](https://docs.github.com/en/actions/reference/security/securely-using-pull_request_target).

The write-capable labeler executes the default-branch workflow and uses
the pinned action with the default-branch label configuration. It does
not check out or execute pull-request code, download artifacts, restore
caches, or use a personal access token. It only grants read access to
repository contents and write access to pull requests. The resolver
queries GitHub for open pull requests matching the source repository ID,
branch and exact head SHA. A stale run, closed PR or unrelated run is
skipped. A fork PR is eligible after GitHub permits its Commit policy
workflow to execute; an unapproved fork workflow cannot trigger automatic
labeling. The existing path rules and synchronization are unchanged.
Release-control labels are not managed by the path-label configuration.

A maintainer can relabel an existing open pull request using the
**Pull request labeler** workflow's manual dispatch on the default branch:

```powershell
gh workflow run pr-labeler.yml --ref main -f pr_number=69
```

Replace the example number with the intended PR. The workflow rejects
invalid numbers and closed PRs. When introducing this workflow change,
the new event triggers are not active until the change exists on the
default branch. After merge, manually dispatch it for an open PR, verify
the run and its expected path labels, and confirm manually assigned
release labels are preserved. Then verify an ordinary automatic run
after a subsequent PR's Commit policy completes. A real fork PR remains
a separate acceptance case.

## macOS runner resilience

CI first requests `macos-15` (ARM64). After cancellation before runner
allocation, the Ubuntu classifier reads the exact workflow attempt's job
and check annotations with read-only permissions. Only the observed hosted
runner acquisition failure together with the ARM64 capacity notice,
runner ID zero, empty runner name and no executed steps permits one
ARM64 retry. A second identical failure permits one `macos-15-intel`
fallback. Unknown failures, API errors, a manually cancelled job without
the exact capacity evidence, and build or test failures do not permit
fallback. Any additional unrecognized annotation also denies fallback.

The first two live PR runs
([52090491097](https://github.com/jfheinrich-eu/tempoflow/actions/runs/52090491097)
and [52100676549](https://github.com/jfheinrich-eu/tempoflow/actions/runs/52100676549))
showed a genuine allocation failure with REST conclusion `cancelled`
but workflow dependency result `abandoned`. Both acceptance logs
recorded `PRIMARY_RESULT: abandoned` and a skipped classifier.
Removing `!cancelled()` alone did not resolve this mismatch.
Dependent jobs use `always()` and explicitly recognize both
`cancelled` and the observed `abandoned` dependency result. The
acceptance gate recognizes the same two context results; neither is
capacity evidence. The REST classifier still requires the exact
`cancelled` conclusion, runner metadata and annotations, and the next
attempt requires its successful positive decision. Unknown context
results fail closed. This does not distinguish an operator cancelling
the whole workflow after valid capacity evidence already exists.
GitHub can retain jobs whose conditions still evaluate true during normal
workflow cancellation. If a normal cancellation does not stop these
jobs, use GitHub's documented
[force-cancel endpoint](https://docs.github.com/en/rest/actions/workflow-runs#force-cancel-a-workflow-run).
A concurrent operator cancellation remains a live acceptance case.

All attempts use the [same composite action](../.github/actions/macos-universal/action.yml):
assert native architecture, configure and build the selected Universal
configuration, run CTest and toolchain verification, and verify both Mach-O slices using
`lipo`. Windows runs independently, without being repeated by this path.
The [policy](../scripts/macos-ci-policy.ps1) is exercised by
[regression tests](../tests/macos-ci-policy.tests.ps1) in Windows CI.

The stable `macos-universal-acceptance` check succeeds only on a full
ARM64 primary or retry, or an Intel success after two independently
proven capacity failures. A skipped, failed or cancelled classifier
cannot authorize fallback. Cancelled attempts remain visible; GitHub
may report the overall workflow as failed even when the acceptance check
passes. Bot approval requires the acceptance check in addition to Windows,
Commit policy and CodeQL. The new bot requirement takes effect after merge
to the default branch. The Intel fallback verifies a Universal binary and
native Intel tests, not native ARM64 behavior; a successful ARM64 native
test remains required for release qualification.

The classifier deliberately matches the observed GitHub annotation wording
exactly. A changed API or annotation fails closed and needs review.
After the condition correction, verify the next actual CI run, including
dependent-job behavior after an allocation cancellation. Source-condition
regression checks guard the workflow wiring; they do not prove GitHub's
scheduler behavior. If no further capacity incident occurs, the alternate
paths remain fixture-tested rather than live-proven. Requiring the stable
acceptance check in the repository ruleset is a separate configuration
decision after the workflow is deployed and verified.

### On-demand macOS Debug verification

Ordinary push and pull-request CI uses Release. The manual CI dispatch has
a `macos_configuration` choice (Release by default or Debug). To collect
native Debug evidence for an approved revision on `main`:

```powershell
gh workflow run ci.yml --ref main -f macos_configuration=Debug
```

All macOS attempts use the same configuration and unchanged capacity
classification, retry and fallback conditions. The composite action
accepts only Release or Debug and selects the matching CMake configure,
build and test presets, toolchain executable and Mach-O artifact paths.
Windows still runs its normal Release build and installer checks.

The Debug gate is named `macos-universal-debug-acceptance`; the
required Release check remains `macos-universal-acceptance`. This prevents
a manual Debug run from satisfying or replacing the Release check used by
bot approval. The gate summary identifies the configuration and accepted
runner path. For #44, record the exact revision and successful native
ARM64 Debug path, not merely an Intel fallback or a green Release check.
A Debug run is neither a public release nor a host-qualification test.
