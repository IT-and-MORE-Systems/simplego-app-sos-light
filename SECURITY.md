# Security Policy

## Supported versions

SimpleGo SOS Light is pre-release software (0.1.0-alpha). Only the latest commit on `main` is supported.

## Reporting a vulnerability

Please report vulnerabilities **privately** through GitHub Private Vulnerability Reporting: https://github.com/IT-and-MORE-Systems/simplego-app-sos-light/security/advisories/new

Never open a public issue for a security problem.

- We acknowledge a report within 72 hours.
- You get a status update within 7 days.
- We follow coordinated disclosure: please give us time to fix before you publish.

## What to include

- The affected file, function or screen
- Steps to reproduce, or a proof of concept
- The impact you expect
- Your name or handle if you want to be credited

## Scope

In scope: the core (`core/`: Morse encoder, signal player, App controller, host interface), the LVGL screens (`ui/`), and the tools in this repository. Of special interest: a path where the App ends while the host still holds a grant (radio paused, background apps suspended, backlight or screen timeout changed) without it being restored, and any input that makes the text field or the encoder misbehave.

Out of scope: the SimpleGo Phone host and its broker (report those in the firmware repository), and vulnerabilities in third-party components (LVGL: report upstream).

SOS Light is a light signal. It is not an emergency call and makes no promise that anyone sees it.
