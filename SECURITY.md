<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Security

## Supported versions

There is no firmware yet. Once there are releases, security fixes are made for the latest released
firmware version, as for the [LGAL Doser](https://github.com/ssiergl/lgal-doser/blob/main/SECURITY.md).

## Reporting a vulnerability

Please **do not open a public issue**. Instead, file a confidential report in the repository
under **Security → Report a vulnerability** (GitHub private vulnerability reporting). Reports
in English or German are welcome.

Helpful details:

- what is affected (circuit, planned interface, shared firmware base),
- what an attacker needs (e.g. access to the home network, a sign-in, physical access),
- steps to reproduce and the impact.

Please do not send real passwords, API keys or engineering keys.

## Security model

The meter will use the firmware base [lgal-core](https://github.com/ssiergl/lgal-core) and with it
the security model of the LGAL Doser: made for the **home network**, own admin password, a secret
per device, no TLS on the web UI. **Do not expose the device to the internet**; use a VPN for remote
access. The model is described here in detail with the first firmware release.
