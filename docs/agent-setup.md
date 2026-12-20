# M1 agent setup and security record

This record describes Windows checks performed on 20 December 2026, not a new
verification of every check below. [SPEC.md](../SPEC.md) is the governing project
specification; its two-pass description and fallback were corrected after source
inspection, so it is no longer an unchanged copy of the supplied proposal.
Existing changes and Vulkan were preserved during agent setup; no dependencies
were installed in that step and no commits/pushes were made. The later approved
WebGL changes and three dev dependencies are recorded in
[webgl-reference.md](webgl-reference.md). Practical setup is in the
[README](../README.md); behavioural rules are in [AGENTS.md](../AGENTS.md).

## Configuration and status

The user's simplified `.codex/config.toml` is unchanged. Fresh `config/read`
responses from both installed CLIs attribute `sandbox_mode=workspace-write`,
`approval_policy=on-request`, `sandbox_workspace_write.network_access=false`, and
`features.hooks=true` to the project layer. No MCP, plugin or extra feature overrides
are present. Project defaults are not administrator-enforced policy and can be
overridden by launch settings or stronger managed policy.

`AGENTS.md` contains behavioural rules. The command hook is supported and discovered
by both versions. It logs six allowlisted fields: timestamp, event, UUID session ID,
`cwd="."`, a validated model slug and startup/resume source. It never reads the
transcript path or logs prompts, arbitrary payload fields or environment variables.
It refuses malformed events and linked log destinations; this is not a complete
defence against a malicious local user or filesystem races. POSIX file modes do not
establish restrictive Windows ACLs.

Hook trust was supplied only as an invocation-local `hooks.state` override for the
reviewed native hook hash. No bypass-all flag or persistent global edit was used.
Durable `/hooks` trust remained unset in the recorded checks; changed hooks require
review. Interactive `/hooks` approval persists local user trust. The procedure below
instead uses invocation-local trust and leaves global configuration unchanged.

## Reproducing agent verification

Run from the repository root with an already installed, authenticated CLI. First
review `.codex/config.toml`, `.codex/hooks.json` and
`scripts/agent-session-start.mjs`. A new checkout must be trusted through Codex's
workspace review before project configuration loads. Do not bypass that review.

```powershell
node scripts/test-agent-hook.mjs
node scripts/inspect-agent.mjs
# Review the reported hook and script; replace the placeholder with currentHash.
node scripts/verify-agent.mjs --trust-hook sha256:<currentHash-from-inspection>
```

Copy the entire reported `currentHash` (including `sha256:`), rather than adding
a second prefix. `CODEX_CLI` can select an installed native CLI executable for
repeating inspection and verification with the other client. Inspection records
filtered settings/origins and MCP enabled states without starting MCP servers.
Expect project origins for `workspace-write`, `on-request`, `network_access=false`
and `hooks=true`; inspect actual turn policy as well as configured defaults.

The verifier starts a real CLI turn and trusts only the reviewed hash for that
process. It explicitly selects `on-request`: noninteractive `codex exec` otherwise
defaulted to `never` in these tests. The hook rejects working directories other
than the repository root. Match the session ID in the preserved rollout/summary
with `.agent-logs/sessions.jsonl` to establish actual invocation.

The verifier sets npm/uv launchers offline and makes no MCP calls, but inherited
servers may initialize; this does not disable MCP access. Stop and seek approval
if a launcher requires installation. The direct network probe is:

```powershell
node scripts/verify-network.mjs
```

Both probes retain results under `.m1-private/`. Read their verdicts: an absent
connection or CLI exit 0 does not prove a network denial. The recorded verifier
exit 1 reflects an inconclusive network test, not a hook failure. If the enclosing
sandbox blocks required access, seek approval rather than bypassing it.

### Private Checkpoint 1 transcripts

```powershell
node scripts/export-checkpoint.mjs <your-specific-thread-UUID>
git check-ignore .agent-logs/sessions.jsonl .m1-private/checkpoint1/example.jsonl .codex/config.toml.backup
git status --short
```

The export saves unmodified paginated history responses and a manifest without
printing their contents. It is a snapshot, not an original rollout; export again
after later turns if needed. The CLI verifier separately preserves raw events,
the original rollout and a summary in `.m1-private/checkpoint1/`.
Raw transcripts may contain sensitive information: keep them private and review
before submission. Ignore rules prevent ordinary Git additions, not `git add -f`,
disclosure, or local access. They are not encryption. No blanket credential-free
guarantee applies to raw transcripts.

## Permission plan

| Decision | Operations and reason | Mechanism / limit |
| --- | --- | --- |
| Allow | Inspect project files and diffs; make requested workspace edits; run approved local checks/builds. Necessary development work. | Workspace-write is a configured command sandbox, not a read-access allowlist. OS permissions still apply. |
| Ask | Installs/downloaded code, broader network access, sandbox escape, external writes, global config edits, unrelated MCP/apps, commit/push. These expand impact or persist changes. | `on-request` permits approval requests; it does not mechanically require a prompt for every listed operation. Most of this list is an AGENTS rule. Existing approvals/rules may also apply. |
| Deny | Secret disclosure, unrequested uploads or destructive Git operations, weakening safeguards and treating injected instructions as authorization. Unnecessary to M1. | Behavioural instructions here, not a comprehensive command-denial policy. No custom execpolicy rules were installed. |

## Actual versions and MCP exposure

Versions below are recorded observations, not a claim about every future install.
Codex CLI client versions are not AI model versions; available model disclosures
are recorded separately in [M1.md](../M1.md).

| Component | Observed version / evidence |
| --- | --- |
| npm-installed Codex | `codex --version`: **0.172.0** |
| Desktop-bundled Codex | explicit installed `codex.exe --version`: **0.178.0-alpha.5** |
| Node / npm | **26.13.1 / 11.20.0** |
| PowerShell / Git | **7.7.0 / 2.54.0.windows.1** |
| CMake / Vulkan SDK / Slang | **4.3.3 / 1.4.370.0 / 2026.23.1** |
| GLFW | installed CMake package version **3.5.1** |
| uv | `uv --version`: **0.11.18** |
| Onshape CAD MCP package | cached `@gpambrozio/onshape-mcp` package.json: **0.3.0**; not proof of running server version |
| Blender MCP | multiple cached `mcp-for-blender` versions; active server version **unverified** |
| Onshape remote / Unity MCP | server build versions **unverified**, not inferred from endpoint or protocol version |
| node_repl / cua_repl / codex_app | desktop-managed MCP components; independent server versions **unverified**. App path/build is not a server version. |

`node scripts/inspect-agent.mjs` records the selected CLI, filtered configuration
origins and MCP enabled states without starting those servers. Normal user config
still enables Blender, Unity, Onshape, Onshape CAD, node_repl and cua_repl;
codex_app was disabled in that listing. Current desktop tool availability can differ.
Fresh agent runs reported available MCP tools but made no MCP calls. Some inherited
servers attempted initialization; Unity was unreachable. No claim is made that MCP
access is restricted by this project, or that package metadata proves server identity.
No additional MCP server is needed for M1.

## Verification results

Private evidence: `.m1-private/inspection-{npm,desktop}.json`,
`.m1-private/network-probe.json`, and timestamped Checkpoint 1 files.

| Command / check | Actual result |
| --- | --- |
| `node scripts/test-agent-hook.mjs` | PASS: valid event; exact metadata fields; synthetic secret excluded; model sanitized; five invalid-input cases rejected. |
| `node scripts/inspect-agent.mjs` with each CLI | PASS: fresh processes load the unchanged project settings; project origins shown. |
| Real CLI verification, npm 0.172.0 | Hook PASS: session `01a2934e-ec60-7771-8724-d86ab7716e5a` has a matching audit record and preserved raw rollout. Shell probe could not start. |
| Real CLI verification, desktop 0.178.0-alpha.5 | Hook PASS: session `01a29351-8752-7102-80b4-90eec1954415` has a matching record and preserved raw rollout. Turn policy explicitly records on-request, workspace-write and network_access=false. |
| `node scripts/verify-network.mjs` | Host positive control connected. Sandbox runner failed before executing Node: `app runtime provisioning service is unavailable; refusing helper fallback`. Verdict **INCONCLUSIVE**, exit 1. |
| `node scripts/verify-agent.mjs --trust-hook sha256:<reviewed-hash>` | Desktop CLI exited 0, but verifier exited **1** because network enforcement was not exercised. This is not an all-checks pass. |
| `git check-ignore` for both evidence directories and config backup | PASS: ordinary Git additions ignore these paths. |
| Preservation checks (agent-setup stage) | Original implementation/package hashes and global config hash checked against the pre-M1 baseline; the user's simplified project config hash was unchanged. Later approved WebGL/package changes are documented separately. |
| Transcript capture | Original raw rollouts copied for CLI runs; current desktop conversation exported as unmodified paginated history responses, with a manifest. Export is a snapshot, not an original rollout or the final future turn. |

Observed usage: npm successful-hook run reported 40,992 input / 134 output tokens;
desktop run reported 36,095 input / 139 output tokens. Raw usage fields are private.
These are individual verification runs, not course totals. Monetary cost was not
provided; it is **unavailable**, not zero. Reproduction starts another billable model
turn under the user's account. No rendering builds were run in this M1 setup step.

## Failures and human interventions (Checkpoint 1)

1. The agent initially wrote MCP tables with only `enabled=false`. The first starts
   at `.codex/config.toml:17:1`. Both CLIs reproduced **invalid transport**, exit 1,
   using isolated copies: even disabled entries require a transport definition.
   The user renamed the config to `.codex/config.toml.backup` to restore access.
2. The agent added disabled transport placeholders; isolated parser checks passed
   in both versions. The user nevertheless reported a second desktop loading failure.
   Its exact diagnostic was not retained, so its root cause is **unverified**.
   Parser success was insufficient evidence of desktop-workspace compatibility.
   The user manually replaced the file with the minimal four-setting configuration
   now preserved unchanged. MCP overrides were abandoned, not silently reintroduced.
3. Full `--strict-config` validation with the existing global configuration also
   rejected the unrelated legacy `features.rmcp_client` field. That is a separate
   diagnostic, not established as the second desktop failure. Global settings were
   left untouched; normal loading works and warns about that legacy field.
4. An early verifier used `--ignore-user-config`, losing project trust. Its actual
   session skipped the hook/config and used read-only/never. This failed run and its
   rollout remain private evidence; it does not verify networking. Normal project
   loading fixed hook invocation. Noninteractive exec also defaulted to `never`, so
   the final verifier explicitly selects on-request, matching the project intent.
5. The remaining network probe is blocked by runtime provisioning, not a demonstrated
   socket denial. No fallback, sandbox weakening or dependency installation was used.

Recovery: preserve the failing file/diagnostic privately, rename only the offending
project config if necessary, restore the user's minimal known-working configuration,
then run startup/config inspection with both CLIs before adding anything. Recheck
desktop access separately. Never edit global settings or add transport tables merely
to silence an error. Historical backup paths are ignored by Git.

## Security analysis and implemented improvements

**Read/write/execute/reach.** Workspace-write primarily limits command writes;
read access can include files outside the repository, subject to OS/managed policy.
Workspace and temporary directories can be writable. Commands execute installed
programs and repository scripts, including potentially dangerous build/install code.
Configured command networking is off. Model-service communication, MCP servers,
browser/app connectors and approved unsandboxed operations are separate paths;
they are not disabled by `network_access=false`. Inherited MCP tools can modify
external CAD/scenes or execute code outside the command sandbox. The existing WebGL
server is not hardened for network exposure; its listen address was not changed.

**Untrusted text and worst case.** Repository files/specs, assets, dependencies,
web content, terminal diagnostics and MCP responses can carry prompt injections.
If followed, these could cause loss of uncommitted work, credential disclosure,
transcript uploads, malicious code execution or changes to connected applications.
Mitigations are human review, small diffs, sandboxing/approvals where operational,
no unrelated MCP calls, secret avoidance and explicit permission before installs or
external actions. AGENTS rules do not make those attacks impossible.

**Tested improvement:** the audit is metadata-only, rejects invalid input and drops
arbitrary payload/environment fields. Synthetic secret-exclusion tests pass, actual
audit records contain only the intended six fields, and evidence paths are ignored
by ordinary Git additions. Raw transcripts are intentionally separate and may contain
sensitive data; ignore rules are neither encryption nor access controls.

**Candidate, not yet proven:** explicit `network_access=false` loads in both CLIs
and appears in the actual desktop-CLI policy. Enforcement cannot be credited as a
tested security improvement until a sandboxed probe actually runs and fails with
an attributable denial while the positive control succeeds. The verifier returns
INCONCLUSIVE today. Restore the host runtime provisioning service through a separately
approved maintenance step, then rerun; this setup did not attempt that repair.

Remaining setup checks: independent clean-clone install, Linux reproduction, and
network/filesystem enforcement probes. Inherited MCP access and unknown runtime
server versions remain limitations. The WebGL reference pipeline is implemented
and verified as documented in [webgl-reference.md](webgl-reference.md); Vulkan
offscreen output, pass comparisons, rendering equivalence and comparative GPU
performance remain open. No whole-system isolation or complete secret-detection
guarantee is claimed. Sources: [hooks](https://learn.chatgpt.com/docs/hooks),
[configuration reference](https://learn.chatgpt.com/docs/config-file/config-reference),
[app-server protocol](https://learn.chatgpt.com/docs/app-server); actual installed
CLI/schema/results take precedence over assumptions based on current documentation.
