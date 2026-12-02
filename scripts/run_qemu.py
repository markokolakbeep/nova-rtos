#!/usr/bin/env python3
"""
NovaRTOS QEMU Runner Script
Runs the bare-metal NovaRTOS Cortex-M3 binary on QEMU lm3s6965evb.
"""

import sys
import os
import subprocess
import signal
import argparse

def main():
    parser = argparse.ArgumentParser(description="Run NovaRTOS in QEMU")
    parser.add_argument("--bin", default="build/rtos_qemu.elf", help="Path to ELF binary")
    parser.add_argument("--timeout", type=float, default=None, help="Optional timeout in seconds")
    parser.add_argument("--semihosting", action="store_true", help="Enable ARM semihosting")
    args = parser.parse_args()

    # Determine script and project directory
    script_dir = os.path.dirname(os.path.realpath(__file__))
    project_dir = os.path.realpath(os.path.join(script_dir, ".."))
    os.chdir(project_dir)

    # Optional toolchain location, set NOVA_TOOLS_BIN / NOVA_TOOLS_LIB if QEMU is not on PATH
    tools_bin = os.environ.get("NOVA_TOOLS_BIN", "")
    tools_lib = os.environ.get("NOVA_TOOLS_LIB", "")

    qemu_cmd = "qemu-system-arm"
    system_qemu = subprocess.run(["which", "qemu-system-arm"], capture_output=True, text=True)
    if system_qemu.returncode == 0:
        qemu_cmd = system_qemu.stdout.strip()
    elif tools_bin and os.path.exists(os.path.join(tools_bin, "qemu-system-arm")):
        qemu_cmd = os.path.join(tools_bin, "qemu-system-arm")

    env = os.environ.copy()
    if tools_lib and os.path.exists(tools_lib):
        curr_ld = env.get("LD_LIBRARY_PATH", "")
        env["LD_LIBRARY_PATH"] = f"{tools_lib}:{curr_ld}" if curr_ld else tools_lib

    if not os.path.exists(args.bin):
        print(f"[ERROR] Binary {args.bin} not found. Please run 'make qemu-build' first.")
        sys.exit(1)

    cmd = [
        qemu_cmd,
        "-M", "lm3s6965evb",
        "-nographic",
        "-kernel", args.bin
    ]
    if args.semihosting:
        cmd.append("--semihosting")

    print(f"\033[36m>>> Launching NovaRTOS on QEMU Cortex-M3 ({args.bin})\033[0m")
    if args.timeout:
        print(f"\033[33m>>> Running for {args.timeout} seconds...\033[0m\n")
    else:
        print("\033[33m>>> Press Ctrl+C to terminate\033[0m\n")

    proc = subprocess.Popen(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    def sig_handler(sig, frame):
        proc.terminate()
        try:
            outs, _ = proc.communicate(timeout=1)
            if outs:
                sys.stdout.write(outs.decode("utf-8", errors="replace"))
        except Exception:
            proc.kill()
        sys.exit(0)

    signal.signal(signal.SIGINT, sig_handler)
    signal.signal(signal.SIGTERM, sig_handler)

    try:
        if args.timeout:
            import time
            start = time.time()
            while time.time() - start < args.timeout:
                line = proc.stdout.readline()
                if not line and proc.poll() is not None:
                    break
                if line:
                    sys.stdout.write(line.decode("utf-8", errors="replace"))
                    sys.stdout.flush()
            proc.terminate()
        else:
            for line in iter(proc.stdout.readline, b""):
                sys.stdout.write(line.decode("utf-8", errors="replace"))
                sys.stdout.flush()
    except KeyboardInterrupt:
        pass
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=1)
            except Exception:
                proc.kill()

if __name__ == "__main__":
    main()
