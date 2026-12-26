# Engineering verification

The feature-frozen development candidate passed private engineering review within the tested scope. The results below apply to the unchanged application and test files. The website has its own browser review.

## Independent execution

The supervisor restored Git history, verified source parity and completed a fresh GCC 14.2 C++17 native Release build. All 45 compilation steps completed without warnings. All 12 native CTest suites passed, including 214 whole-image comparisons and 2,165 transaction and targeted checks. The latter total comprises 27 transaction checks, 2,111 targeted checks and 27 queue checks.

## Reviewed desktop evidence

Developer runs on Ubuntu covered Release, Debug and combined AddressSanitizer and UndefinedBehaviorSanitizer. Each build passed 12 CLI suites and 15 desktop suites. The desktop total includes the 12 native suites. Qt ran 29 distinct offscreen methods plus one separately displayed Release workflow on Xvfb. Repeated builds, setup, cleanup and skips add no methods. The standalone Linux application opened an image and exited successfully.

Windows UCRT64 passed the Release and Debug suites under short temporary paths. Link checks and path handling have [documented limits](LIMITATIONS.md).

## Distribution verification (PF-DIST-M02)

A fresh Windows UCRT64 Release build from the frozen 109 application inputs completed 74/74 steps without compiler warnings using GCC 16.1.0, Qt 6.11.1, CMake 3.31.6 and Ninja 1.12.1. With a short temporary directory, all 15 CTest suites passed (12 native and 3 desktop suites). A first run with a deep temporary directory reproduced the documented refinement timeout; the short-path rerun passed. The CLI reported 0.4.2-dev and produced the expected sharpen PNG (7,016 bytes, SHA-256 `e0ca9e48369caf3c5be32542875a20b712e083414ad417078ae69fbefee5bd47`).

The R1 reconciled 32,353,558-byte Windows ZIP was re-verified independently: SHA-256 `416159571eea1c83d211088789d392b2b3e4a56c659200d688eeafea656a3319`, 101 entries, 100/100 payload hashes, 30 x86-64 PE files, no duplicate or unsafe paths, and no debug sections, PDBs or delay imports. The untouched packaged GUI was extracted to plain, spaced and Unicode folders and launched in a sanitized environment from an unrelated working directory. Three runs loaded PNG, opened Batch Studio, Forge Recipes and Forge Lab, exercised Document Studio apply/undo, Brightness preview/apply/undo, Detail Sharpen, refused an existing-file overwrite through the real Save dialog, preserved the original, exported a fresh PNG matching the CLI digest, loaded the local Windows platform plugin and exited 0. A separate JPEG load probe passed. These are isolated-process checks on the same Windows 11 build PC, not a clean-machine test. See [limitations](LIMITATIONS.md).

## Resource and lifetime checks

- Each memory configuration repeated 30 open, preview, apply, undo, export, reset, replacement and shutdown cycles. Normal ASan and UBSan peaked at 641,368 KiB. Reducing quarantine for diagnosis yielded 212,980 KiB. Live allocation totals ended near 12 MB in both runs. No sanitizer finding was reported. Qt caching and allocator retention contributed to the observed growth. Longer sessions remain unqualified.
- Each of the Release and standard sanitizer runs completed 25 lifecycle cycles covering cancellation, queue publication, recipe persistence, Lab sampling, workspace changes and shutdown.
- A synthetic 6,000 × 4,000 image completed the Linux Release workflow, including blur, sharpen, Undo, inspection and PNG export. Process peak RSS was 404,484 KiB. Both maximum-length single-pixel strips loaded and oversized inputs were rejected.
