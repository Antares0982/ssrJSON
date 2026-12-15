# Security Policy

## Supported Versions

ssrJSON is currently in beta (`0.0.x`). Security fixes are only provided for the latest released version; older releases do not receive backports.

| Version | Supported |
| ------- | --------- |
| Latest release (`0.0.x`) | :white_check_mark: |
| Older releases | :x: |

## Reporting a Vulnerability

**Please do not report security vulnerabilities through public GitHub issues, pull requests, or discussions.**

Instead, please report them privately using one of the following channels:

1. **GitHub Private Vulnerability Reporting (Preferred):**
   Submit a report at https://github.com/Antares0982/ssrJSON/security/advisories/new.
2. **Email (Fallback):**
   Send details to `antares0982@gmail.com` with `[SECURITY]` in the subject line.

### What to Include

To help reproduce and triage the issue quickly, please include:

- A concise description of the vulnerability and its potential impact.
- A minimal proof-of-concept (PoC) script or input that reproduces the issue.
- Output of `ssrjson.get_current_features()`.
- ssrJSON version, CPython version (including whether it is a free-threaded build), operating system, and CPU architecture.
- Build flags if compiled from source (e.g., `BUILD_FREE_THREADING`, `ASAN_ENABLED`, custom SIMD flags).

### Response and Disclosure

Reports are handled on a best-effort basis. We aim to acknowledge receipt within a few days, investigate and prepare a fix privately, and coordinate public disclosure (and a GitHub Security Advisory / CVE if warranted) once a patched release is available.

## Scope

### In Scope

Because ssrJSON is a C extension using SIMD kernels and direct buffer manipulation, security reports are especially welcome for:

- Memory corruption (heap/stack buffer overflow, out-of-bounds read/write, use-after-free, double-free).
- Integer overflows leading to incorrect buffer sizing or memory unsafety.
- Unhandled crashes (segfaults, aborts, assertion failures) or reference-counting errors triggered by untrusted JSON input in `loads` or valid Python/NumPy objects in `dumps` / `dumps_to_bytes`.

### Out of Scope

The following are not considered security vulnerabilities (please open a regular issue if you want to discuss bugs or improvements):

- **Lock-free free-threading builds (`-DFREE_THREADING_LOCKFREE=ON`):** These source-only builds are not distributed on PyPI; avoiding concurrent mutation races on the same container is the caller's responsibility.
- **Expected lock-order deadlocks in free-threading builds:** As documented in the README, encoding locks `dict`/`list` objects outer-to-inner; locking in the opposite order from user code may deadlock by design.
- **Untrusted `type=` models in `loads(data, type=Model)`:** Model classes passed to `type=` are trusted inputs; resolving annotations, calling descriptors, `default_factory`, or `__post_init__` intentionally executes Python code.
- **Untrusted arguments to `setup_numpy_types()`:** Passing forged or malicious module objects is not a supported threat model.
- **Resource exhaustion from legitimately huge inputs:** Callers processing untrusted payloads should enforce input size limits at the application boundary.
- **Non-security bugs or documented behavior differences** from Python's stdlib `json` module.
