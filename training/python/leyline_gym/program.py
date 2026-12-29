"""The running game: one process, spoken to in lines of JSON."""

import json
import os
import subprocess
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


class ProgramError(RuntimeError):
    """The program refused a request, or is gone."""


def _setting(name: str) -> str | None:
    """From the environment, or else from the `.env` of the checkout this lies in."""
    if name in os.environ:
        return os.environ[name]
    try:
        lines = (ROOT / ".env").read_text().splitlines()
    except OSError:
        return None
    for line in lines:
        key, _, value = line.partition("=")
        if key.strip() == name:
            return os.path.expandvars(os.path.expanduser(value.strip().strip("\"'")))
    return None


def command() -> list[str]:
    """How to start it: LEYLINE_GYM is the program, LEYLINE_CONTENT the exported tables, LEYLINE_DATA AzerothCore's data."""
    program = _setting("LEYLINE_GYM") or str(ROOT / "out" / "gym")
    content = _setting("LEYLINE_CONTENT") or str(ROOT / "out" / "content")
    data = _setting("LEYLINE_DATA")
    if data is None:
        raise ProgramError("LEYLINE_DATA must name AzerothCore's data directory (dbc, maps, mmaps, vmaps)")
    if not Path(program).exists():
        raise ProgramError(f"there is no program at {program}: build it with tools/dev blood build gym.main -o out/gym")
    return [program, content, data]


class Program:
    """One process with any number of episodes. Each request gets one answer, in order."""

    def __init__(self) -> None:
        self._process = subprocess.Popen(command(), stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self._lock = threading.Lock()

    def send(self, request: dict) -> None:
        try:
            self._process.stdin.write(json.dumps(request).encode() + b"\n")
            self._process.stdin.flush()
        except OSError as error:
            raise ProgramError("the program is gone") from error

    def receive(self) -> dict:
        line = self._process.stdout.readline()
        if not line:
            raise ProgramError(f"the program ended with status {self._process.wait()}")
        answer = json.loads(line)
        if "error" in answer:
            raise ProgramError(answer["error"])
        return answer

    def ask(self, request: dict) -> dict:
        """Safe to use from several threads."""
        with self._lock:
            self.send(request)
            return self.receive()

    def close(self) -> None:
        self._process.stdin.close()
        self._process.stdout.close()
        self._process.wait()


_shared: Program | None = None
_shared_lock = threading.Lock()


def shared() -> Program:
    """The one program that all single environments of this Python process play in. It ends with it."""
    global _shared
    with _shared_lock:
        if _shared is None or _shared._process.poll() is not None:
            _shared = Program()
        return _shared
