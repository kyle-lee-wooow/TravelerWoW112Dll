"""Windows pipe client: python heal_pipe_client.py PID [command]."""
import ctypes
from ctypes import wintypes
import json
import sys
import math

_call = ctypes.WinDLL("kernel32", use_last_error=True).CallNamedPipeW
_call.argtypes = [wintypes.LPCWSTR, ctypes.c_void_p, wintypes.DWORD,
                  ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD),
                  wintypes.DWORD]
_call.restype = wintypes.BOOL


def command(pid: int, text: str, timeout_ms: int = 2000) -> str:
    """One connection per command; returned ok means dispatch, not spell success."""
    if pid <= 0 or not text or len(text.encode("utf-8")) > 1023:
        raise ValueError("Invalid PID or command length")
    data = text.encode("utf-8")
    request = ctypes.create_string_buffer(data)
    response = ctypes.create_string_buffer(262144)
    received = wintypes.DWORD()
    pipe = rf"\\.\pipe\TravelerRouteControl_PID_{pid}"
    if not _call(pipe, request, len(data), response, len(response),
                 ctypes.byref(received), timeout_ms):
        raise ctypes.WinError(ctypes.get_last_error())
    result = response.raw[:received.value].decode("utf-8")
    if result.startswith("error:"):
        raise RuntimeError(result)
    return result


def healstate(pid: int) -> dict:
    return json.loads(command(pid, "healstate"))


def highlight(pid: int, guid: int, icon: str) -> str:
    """Register a local GUID-bound nameplate icon."""
    if type(guid) is not int or not 0 < guid < 2**64:
        raise ValueError("guid must be a positive uint64")
    if icon not in ("skull", "star", "circle", "diamond", "moon", "triangle"):
        raise ValueError("Unsupported highlight icon")
    return command(pid, f"highlight {guid} {icon}")


def highlight_clear(pid: int) -> str:
    return command(pid, "highlight clear")


def highlight_status(pid: int) -> dict:
    return json.loads(command(pid, "highlight status"))


def enemies(pid: int, sample_seq: int = 0, offset: int = 0) -> dict:
    """Read one page; continue with its sample_seq and next_offset, or restart on expiry."""
    if type(sample_seq) is not int or type(offset) is not int or sample_seq < 0 or offset < 0:
        raise ValueError("sample_seq and offset must be nonnegative integers")
    if not sample_seq and offset:
        raise ValueError("offset requires a sample_seq")
    text = "enemies" if not sample_seq else f"enemies {sample_seq} {offset}"
    return json.loads(command(pid, text))


def chat_poll(pid: int, after_seq: int = 0) -> dict:
    """Non-destructive bounded chat read; use returned next_seq for the next poll."""
    if type(after_seq) is not int or not 0 <= after_seq <= 9007199254740991:
        raise ValueError("after_seq must be an exact nonnegative Lua integer")
    return json.loads(command(pid, f"chat poll {after_seq}"))


def cooldown(pid: int, spell_id: int) -> dict:
    """Client cooldown only; ready does not imply mana/range/LoS eligibility."""
    if isinstance(spell_id, bool) or not isinstance(spell_id, int) or spell_id <= 0:
        raise ValueError("spell_id must be a positive integer")
    return json.loads(command(pid, f"cooldown {spell_id}"))


def luaquery(pid: int, expression: str) -> dict:
    """Evaluate a single Lua expression; returns a typed JSON envelope, including errors."""
    if not expression.strip() or any(c in expression for c in '\r\n\0'):
        raise ValueError("Expression must be a nonempty single line without NUL")
    return json.loads(command(pid, "luaquery " + expression))


def spells(pid: int) -> list[str]:
    result = json.loads(command(pid, "spells"))
    names = result.get("spells")
    if not isinstance(names, list) or not all(isinstance(name, str) for name in names):
        raise ValueError("Invalid spells response")
    return names


def cast(pid: int, spell: str, target_name: str) -> str:
    if not target_name or any(c.isspace() for c in target_name):
        raise ValueError("Target must be a single character-name token")
    return command(pid, f"cast {spell} {target_name}")


def castguid(pid: int, spell: str, guid: int | str) -> str:
    """Dispatch against an exact living attackable GUID; observe cast outcome separately."""
    text = str(guid)
    if not text.isascii() or not text.isdigit() or not 0 < int(text) < 2**64:
        raise ValueError("GUID must be a positive decimal uint64")
    if not spell.strip() or len(spell.encode('utf-8')) > 256 or any(c in spell for c in '\r\n\0'):
        raise ValueError("Invalid spell name")
    return command(pid, f"castguid {spell} {text}")


def backto_status(pid: int) -> dict:
    return json.loads(command(pid, "backto status"))


def stopcast(pid: int) -> str:
    return command(pid, "stopcast")


def moveto(pid: int, x: float, y: float) -> str:
    """One-shot world-coordinate CTM, using the player's current Z."""
    if not math.isfinite(x) or not math.isfinite(y):
        raise ValueError("Coordinates must be finite")
    return command(pid, f"moveto {x:.9g} {y:.9g}")


def stopmove(pid: int) -> str:
    return command(pid, "stopmove")


def rightclickworld(pid: int, x: float, y: float, z: float | None = None) -> str:
    """Confirm a pending ground spell at world coordinates; ok means client dispatch."""
    if not math.isfinite(x) or not math.isfinite(y) or (z is not None and not math.isfinite(z)):
        raise ValueError("Ground coordinates must be finite")
    text = f"rightclickworld {x:.9g} {y:.9g}"
    if z is not None:
        text += f" {z:.9g}"
    return command(pid, text)


def backto(pid: int, x: float, y: float, facing: float | None = None) -> str:
    """Backward waypoint, facing in radians [0, 2*pi). See STRATHOLME_PIPE.md."""
    if not math.isfinite(x) or not math.isfinite(y):
        raise ValueError("Coordinates must be finite")
    text = f"backto {x:.9g} {y:.9g}"
    if facing is not None:
        if not math.isfinite(facing) or not 0 <= facing < math.tau:
            raise ValueError("Facing must be in [0, 2*pi)")
        text += f" {facing:.9g}"
    return command(pid, text)


def jump(pid: int) -> str:
    """Dispatch native Jump on this client's main thread, independent of focus."""
    return command(pid, "jump")


def stopfollow(pid: int) -> str:
    """Tap native left turn on the target client's main thread."""
    return command(pid, "stopfollow")


def lootnear(pid: int, mode: str = "") -> str:
    """Interact with nearby lootable corpses; all starts a bounded batch."""
    if mode not in ("", "all", "stop", "status"):
        raise ValueError("mode must be empty, all, stop or status")
    return command(pid, "lootnear" + (" " + mode if mode else ""))


def lua(pid: int, script: str) -> str:
    """Execute one-line Lua on the game main thread; no Lua return value."""
    if not script.strip() or any(c in script for c in '\r\n\0'):
        raise ValueError('Lua must be a nonempty single line without NUL')
    return command(pid, 'lua ' + script)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("Usage: python heal_pipe_client.py PID [command]")
    pid = int(sys.argv[1])
    text = " ".join(sys.argv[2:]) or "healstate"
    result = command(pid, text)
    print(json.dumps(json.loads(result), ensure_ascii=False, indent=2)
          if text in ("healstate", "spells") or text.startswith("chat poll ") else result)
