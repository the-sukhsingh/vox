"""Embeds assets/vox.ico into an exe as icon group #1 (used by Explorer, taskbar, tray and window icon)."""
import ctypes
import struct
import sys
from ctypes import wintypes

RT_ICON, RT_GROUP_ICON = 3, 14
LANG_NEUTRAL = 0


def main(exe: str, ico: str) -> None:
    data = open(ico, "rb").read()
    _, kind, count = struct.unpack_from("<HHH", data, 0)
    assert kind == 1, "not an .ico"

    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    k32.BeginUpdateResourceW.argtypes = [wintypes.LPCWSTR, wintypes.BOOL]
    k32.BeginUpdateResourceW.restype = wintypes.HANDLE
    k32.UpdateResourceW.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, wintypes.WORD, ctypes.c_void_p, wintypes.DWORD]
    k32.UpdateResourceW.restype = wintypes.BOOL
    k32.EndUpdateResourceW.argtypes = [wintypes.HANDLE, wintypes.BOOL]
    k32.EndUpdateResourceW.restype = wintypes.BOOL

    h = k32.BeginUpdateResourceW(exe, False)
    if not h:
        raise ctypes.WinError(ctypes.get_last_error())

    group = struct.pack("<HHH", 0, 1, count)
    for i in range(count):
        w, ht, colors, _r, planes, bits, size, offset = struct.unpack_from("<BBBBHHII", data, 6 + i * 16)
        blob = data[offset:offset + size]
        buf = ctypes.create_string_buffer(blob, len(blob))
        rid = i + 1
        if not k32.UpdateResourceW(h, RT_ICON, rid, LANG_NEUTRAL, buf, len(blob)):
            raise ctypes.WinError(ctypes.get_last_error())
        group += struct.pack("<BBBBHHIH", w, ht, colors, 0, planes, bits, size, rid)

    gbuf = ctypes.create_string_buffer(group, len(group))
    if not k32.UpdateResourceW(h, RT_GROUP_ICON, 1, LANG_NEUTRAL, gbuf, len(group)):
        raise ctypes.WinError(ctypes.get_last_error())
    if not k32.EndUpdateResourceW(h, False):
        raise ctypes.WinError(ctypes.get_last_error())
    print(f"embedded {count} icon sizes into {exe}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
