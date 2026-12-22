"""tools/ps3tool.py's three AES versions (pycryptodome, Windows' bcrypt.dll, pure Python) give the same bytes.

    python -I tests/test_ps3tool_aes.py

Setup's embeddable Python has no pycryptodome: without bcrypt.dll the 3 GB package took almost 3 hours to unpack."""
import hashlib
import importlib.util
import os
import sys
import time

TOOL = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools", "ps3tool.py")


def load(**env):
    for k in ("PS3TOOL_NO_CRYPTO", "PS3TOOL_AES"):
        os.environ.pop(k, None)
    os.environ.update(env)
    spec = importlib.util.spec_from_file_location("ps3tool_" + "_".join(env.values() or ["auto"]), TOOL)
    m = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = m
    spec.loader.exec_module(m)
    return m


def results(m):
    data = b"".join(hashlib.sha256(bytes([i])).digest() for i in range(128))      # 4 KB
    out = []
    for bits in (128, 192, 256):
        key = hashlib.sha256(b"key%d" % bits).digest()[:bits // 8]
        for iv in (hashlib.md5(b"iv").digest(), b"\xff" * 15 + b"\xfe", b"\0" * 8 + b"\xff" * 7 + b"\xf0"):
            for n in (0, 16, 4096):
                out += [m.ecb_encrypt(key, data[:n]), m.ecb_decrypt(key, data[:n]), m.cbc_decrypt(key, iv, data[:n])]
            for n in (0, 1, 16, 1000, 4096):
                out.append(m.ctr_crypt(key, iv, data[:n]))
    return out


def main():
    slow, auto = load(PS3TOOL_NO_CRYPTO="1"), load()
    assert slow._CryptoAES is None and slow._winaes is None
    want = results(slow)
    print("python %s; pycryptodome: %s" % (sys.version.split()[0], auto._CryptoAES is not None))
    assert results(auto) == want, "the default AES differs from pure Python"
    for first, n in ((0, 5), ((1 << 64) - 2, 5), ((1 << 128) - 2, 5), (0x1234 << 64, 3)):
        old = b"".join(((first + i) & ((1 << 128) - 1)).to_bytes(16, "big") for i in range(n))
        assert auto._counters(first, n) == old, "counters from %x" % first
    if os.name == "nt":
        win = load(PS3TOOL_AES="windows")
        assert win._winaes is not None, "bcrypt.dll was not used"
        assert results(win) == want, "bcrypt.dll differs from pure Python"
        t = time.time()
        win.ecb_encrypt(bytes(16), bytes(64 << 20))
        mbs = 64 / max(1e-6, time.time() - t)
        print("bcrypt.dll: %.0f MB/s" % mbs)
        assert mbs > 20, "bcrypt.dll is far too slow"
    print("OK: %d results the same" % len(want))


if __name__ == "__main__":
    main()
