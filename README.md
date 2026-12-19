# SentinelEV

Safety-Aware Electric Vehicle Control Unit · PES University · Wipro Automotive Value-Added Course

Educational C11 simulation for the SmartEV 70-second drive. **Foundation only.** The binary checks initialization and exits. No drive, sensor processes, network traffic, missions, bonus features or GPS results exist yet. This software is unsuitable for real vehicle control.

## Build on Ubuntu or WSL2

From the repository root with GCC, GNU Make and Bash installed, run

```bash
make smoke
bash run.sh
```

Expect STOPPED, 0 km/h, 0% PWM, 80% SOC and an explicit message that no missions ran. Arguments including the planned `--soc 21` currently fail. Each launch through the script saves the last program log as `logs/previous.log` and writes `logs/output.log`. Build failures leave those logs alone. Use `make clean` to remove the binary.

## Start here

1. Read [the scenario and ownership split](MASTER_CONTEXT.md).
2. Use [the interface contract](INTERFACE_CONTRACT.md) and headers in `include/` for parallel development.
3. Follow [the collaboration and verification rules](AGENTS.md). Put fixtures in `scenarios/`, tests in `tests/` and the eventual report in `docs/`.

[GitHub repository](https://github.com/vanyacr/SentinelEV)
