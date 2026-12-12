# Security Policy

RIXE is under active development. No public release channel is currently declared as a supported production release.

## Reporting a vulnerability

- Do not publish an exploitable vulnerability, proof-of-concept exploit, credential, token, or private player data in a public issue or pull request.
- Use GitHub private vulnerability reporting, enabled on this repository: **Security** tab, **Report a vulnerability** ([direct link](https://github.com/zouavi/FRAYSHIFT/security/advisories/new)).
- If private reporting is unavailable, contact the repository owner through the GitHub profile and request a private reporting route. Do not include secrets in the initial public message.
- Include the affected commit or build, the impacted component, reproduction steps, expected and observed behaviour, and a severity/impact summary. Redact personal data and authentication material.
- Do not test against other players' systems or services without permission.

## Local Unreal editor automation

- The optional Unreal MCP plugins are Editor tooling, not a public game service. The shared project default keeps automatic MCP server startup disabled; enable it only on a developer machine that needs the integration.
- A community dedicated-server target exists (`Source/fpsServer.Target.cs`), but no server executable has been built or packaged: that needs an Unreal Engine source build. The person who runs it can kick and ban (until the process stops); there is no server password, permanent ban list or remote administration. Read [docs/DEDICATED_SERVER.md](docs/DEDICATED_SERVER.md) before exposing any server.
- Epic documents the Editor MCP listener as loopback-only by default and without an authentication layer. Keep it bound to `127.0.0.1` / localhost, do not expose its port to a LAN or the Internet, and do not add untrusted origins. Stop the server when it is not needed. See [Epic's Unreal MCP security guidance](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor).
- Keep per-user MCP preferences in the ignored `Saved/Config/<Platform>Editor/EditorPerProjectUserSettings.ini`; do not commit personal auto-start or listener settings to the shared project defaults.

## Scope and status

- Treat the default branch as the current source of truth and verify the exact commit before reporting.
- Reports about Unreal Engine, Epic content, or third-party plugins should identify the relevant upstream component and version.
- A green static CI run does not mean the packaged game or its network security has been fully tested.
