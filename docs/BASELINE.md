# SmartOS - xv6 Baseline

## Source
- Project: MIT xv6 for RISC-V
- Repository: https://github.com/mit-pdos/xv6-riscv
- Upstream branch: riscv
- Source commit: fa2ddcb

## Development Environment
- Host: Windows with VMware Workstation
- Guest OS: Ubuntu 22.04.1 LTS
- GCC: 11.3.0
- RISC-V GCC: 11.4.0
- GNU Make: 4.3
- QEMU: 6.2.0
- GDB: 12.1

## Build Status
- xv6 source downloaded successfully.
- Kernel compilation completed.
- Filesystem image generated successfully.
- QEMU boot: Pending verification.
- Current QEMU version is below the 7.2 minimum specified by the upstream Makefile.

## Development Policy
- Original xv6 source is preserved as the baseline.
- SmartOS modifications will be implemented incrementally.
- Development is taking place on phase-specific Git branches.
- The main branch will remain unchanged.
