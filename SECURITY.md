# Security policy

## Reporting a vulnerability
Please report security problems privately through GitHub: **Security → Report a vulnerability**
on this repository. Don't open a public issue. Reports are answered as soon as possible; this is a
volunteer project with no fixed response time.

In scope: our code, build scripts and CI (for example a crafted `Data/` file, saved game or disc image that
crashes or exploits the reimplementation, or a workflow that leaks a token). Problems in a library of `third_party/` belong
to its own project, but tell us too if `jpog` is affected, so that we can update it.

Out of scope: the original game, its executables and DLLs, and its copy protection. This project
never works around the copy protection (see `CONTRIBUTING.md`).

## Supported versions
Only the latest `main` is supported; there are no releases yet.
