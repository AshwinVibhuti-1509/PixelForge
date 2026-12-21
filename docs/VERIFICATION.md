# Engineering verification

The feature-frozen development candidate passed private engineering review within the tested scope. The results below apply to the unchanged application and test files. The website has its own browser review.

## Independent execution

The supervisor restored Git history, verified source parity and completed a fresh GCC 14.2 C++17 native Release build. All 45 compilation steps completed without warnings. All 12 native CTest suites passed, including 214 whole-image comparisons and 2,165 transaction and targeted checks. The latter total comprises 27 transaction checks, 2,111 targeted checks and 27 queue checks.

## Reviewed desktop evidence

Developer runs on Ubuntu covered Release, Debug and combined AddressSanitizer and UndefinedBehaviorSanitizer. Each build passed 12 CLI suites and 15 desktop suites. The desktop total includes the 12 native suites. Qt ran 29 distinct offscreen methods plus one separately displayed Release workflow on Xvfb. Repeated builds, setup, cleanup and skips add no methods. The standalone Linux application opened an image and exited successfully.

Windows UCRT64 passed the Release and Debug suites under short temporary paths. Link checks and path handling have [documented limits](LIMITATIONS.md).

## Resource and lifetime checks

- Each memory configuration repeated 30 open, preview, apply, undo, export, reset, replacement and shutdown cycles. Normal ASan and UBSan peaked at 641,368 KiB. Reducing quarantine for diagnosis yielded 212,980 KiB. Live allocation totals ended near 12 MB in both runs. No sanitizer finding was reported. Qt caching and allocator retention contributed to the observed growth. Longer sessions remain unqualified.
- Each of the Release and standard sanitizer runs completed 25 lifecycle cycles covering cancellation, queue publication, recipe persistence, Lab sampling, workspace changes and shutdown.
- A synthetic 6,000 × 4,000 image completed the Linux Release workflow, including blur, sharpen, Undo, inspection and PNG export. Process peak RSS was 404,484 KiB. Both maximum-length single-pixel strips loaded and oversized inputs were rejected.
