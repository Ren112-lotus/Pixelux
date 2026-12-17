"""Exercise the Pixelux and Shiranagi examples through a real, synchronous pipe."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def exercise(program, gpu):
    with tempfile.TemporaryDirectory(prefix="pixelux-agent-") as work:
        # Exercise native command-line paths and UTF-8 JSON names separately.
        directory = Path(work) / "検証 データ"
        args = [program, "--agent", "--output-dir", directory]
        if gpu:
            args.append("--gpu-capture")
        with subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              text=True, encoding="utf-8", bufsize=1) as child:
            serial = 0

            def send(cmd, *, expected=True, **data):
                nonlocal serial
                serial += 1
                request = {"id": serial, "cmd": cmd, **data}
                print(json.dumps(request), file=child.stdin, flush=True)
                # Read before sending the next request. Buffered responses fail here.
                response = json.loads(child.stdout.readline())
                if response.get("id") != serial or response.get("ok") is not expected:
                    raise RuntimeError(f"{request!r} -> {response!r}")
                return response

            try:
                info = send("info")
                if info["tick"] != 0 or info["protocol"] != "pixelux-agent/1":
                    raise RuntimeError(info)
                start = send("query")["state"]
                for step in range(1, 11):
                    moved = send("step", ticks=3, input={"axis": 1})
                    if moved["tick"] != 3 * step or moved["advanced"] != 3:
                        raise RuntimeError(moved)
                state = moved["state"]
                if "collision" not in state or state == start:
                    raise RuntimeError(state)
                original = send("hash")["hashes"]
                shot = send("capture", path="歩行.png")
                backend = "vulkan" if gpu else "canvas"
                if (info["captureBackend"] != backend or shot["capture"]["backend"] != backend or
                        send("hash")["hashes"] != original):
                    raise RuntimeError("Capture used the wrong backend or changed simulation state")
                image = (directory / "歩行.png").read_bytes()
                width, height = struct.unpack(">II", image[16:24])
                if (image[:8] != b"\x89PNG\r\n\x1a\n" or shot["tick"] != 30 or
                        width != shot["capture"]["width"] or height != shot["capture"]["height"]):
                    raise RuntimeError(shot)
                send("step", ticks=-1, expected=False)
                send("step", input={"axis": 2**64 - 1}, expected=False)
                send("step", fields=["collision", "collision"], expected=False)
                send("reset", seed=2**32, expected=False)
                send("step", capture="../escape.png", expected=False)
                send("capture", path="../escape.png", expected=False)
                if send("query")["state"] != state:
                    raise RuntimeError("Rejected command changed the game")
                send("save", path="入力.tape")
                if send("reset")["state"] != start:
                    raise RuntimeError("Reset changed initial state")
                if send("replay", path="入力.tape")["state"] != state or send("hash")["hashes"] != original:
                    raise RuntimeError("Replay diverged")
                if "scale" in info["parameters"]:
                    reset = send("reset", args=["--mint", "--unarmed"])
                    if reset["state"]["armed"] or len(original) != 6:
                        raise RuntimeError(reset)
                    send("set", name="scale", value=2)
                    rows = send("measure", input={"jump": True}, ticks=24, fields=["height"])["samples"]
                    if rows[-1]["state"]["height"] <= 0:
                        raise RuntimeError(rows)
                else:
                    send("set", name="speed", value=60)
                    rows = send("measure", input={"axis": 1}, ticks=24, fields=["velocity"])["samples"]
                    if rows[-1]["state"]["velocity"][0] != 60:
                        raise RuntimeError(rows)
                if len(rows) != 24 or send("perf")["performance"]["samples"] < 24:
                    raise RuntimeError("Missing samples")
                send("quit")
                if child.wait(timeout=10) or child.stdout.read():
                    raise RuntimeError("Unexpected exit code or extra stdout")
                return {"ok": True, "app": info["app"], "requests": serial, "ticks": 30,
                        "width": width, "height": height, "gpu": gpu}
            finally:
                if child.poll() is None:
                    child.kill()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=Path)
    parser.add_argument("--gpu", action="store_true")
    parser.add_argument("--help-json", action="store_true", help="show machine-readable help and exit")
    if sys.argv[1:] == ["--help-json"]:
        print(json.dumps({"tool": "agent-smoke.py", "usage": parser.format_usage().strip(),
                          "options": ["--gpu", "--help", "--help-json"]}))
        sys.exit(0)
    options = parser.parse_args()
    print(json.dumps(exercise(options.program.resolve(), options.gpu)))
