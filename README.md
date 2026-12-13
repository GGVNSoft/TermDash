# TermDash

A minimalist terminal system monitor for Linux written in **C++17** and **ncursesw**. Reads metrics directly from `/proc` and `statvfs` with zero heavy external dependencies.

## Features
- **CPU & RAM** — overall CPU load and memory usage with color-coded progress bars.
- **Storage & Network** — mounted filesystem usage and live `RX` / `TX` throughput per network interface.
- **Processes** — live process table parsed from `/proc/[pid]` (`PID`, command, state, `CPU%`, `MEM%`, `RSS`).
- **Boxed TUI** — clean UTF-8 bordered panels that automatically adapt to terminal resize events.

## Dependencies
- C++17 compatible compiler (`g++` or `clang++`)
- `cmake` (3.10+)
- `ncurses` with wide-character support (`libncurses-dev` / `ncurses-devel`)

## Build & Run

```bash
mkdir build && cd build
cmake ..
make
./termdash
```
Keybindings
- c — sort processes by CPU%
- m — sort processes by MEM% / RSS
- q or Esc — quit
