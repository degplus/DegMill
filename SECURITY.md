# Security Policy

## Scope & Privacy Design

DegMill runs **100% offline**, performs **no background network connections**, and collects **no telemetry**.

Security issues most relevant to DegMill involve:
- Malformed or crafted input files causing crashes, memory corruption, or out-of-bounds reads/writes in parsers (`.deg` ZIP/JSON containers, `.art`/`.rlf` legacy readers, `.dxf`, `.svg`, `.stl`, `.igs`/`.stp`, or `.degpost` post-processor presets).
- Path traversal or unsafe file extraction in container handling.
- Post-processor output anomalies that could cause unsafe CNC machine commands.

## Reporting a Vulnerability

Please **do not** open a public GitHub Issue for security vulnerabilities or crash exploits before they are reviewed.

Instead, report vulnerabilities privately through GitHub:
1. Open the **Security** tab of `degplus/DegMill`.
2. Click **Advisories** → **Report a vulnerability** (GitHub Private Vulnerability Reporting).
3. Include:
   - DegMill version (`Help → About DegMill...` → `Copy System Info`)
   - Operating system and architecture
   - Clear reproduction steps or a minimal sanitized sample file
   - Observed crash/behavior and potential impact

## Release Integrity Verification

Official release archives published on GitHub Releases include:
- `SHA256SUMS.txt` checksums for every binary package

Always verify the archive SHA-256 hash before extracting or running downloaded binaries.
