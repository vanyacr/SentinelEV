# SentinelEV working agreements

- The current milestone is the shared foundation. Implement individual features only when assigned. Keep incomplete work explicit. Never print simulated success or add no-op success handlers.
- Read MASTER_CONTEXT.md and INTERFACE_CONTRACT.md before editing. Coordinate shared header changes with both owners and update the contract, tests and Makefile together.
- Vanya owns control.h and control modules. Partner owns platform modules and the partner section of platform.h. Coordinate changes to vehicle.h, shared declarations, main, scripts and reports.
- Use C11, POSIX APIs and Bash on Ubuntu. No Python or JavaScript runtime dependency. Keep the parent as sole vehicle writer. Use simulation ticks for decisions and avoid global mutable vehicle state.
- Add sources explicitly to the build. Keep stdout deterministic and diagnostics on stderr. Never commit generated logs or binaries.
- Run make -B smoke and bash run.sh for this milestone. Replace the foundation-only expectations when integrating the drive. Add focused boundary tests with each feature. Record commands and observed outcomes, including failures and untested behavior.
- Keep the project educational. Do not claim safety certification, guaranteed marks or route completion without evidence.
