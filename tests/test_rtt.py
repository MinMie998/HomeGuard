import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/rtt"))
from capture import Decoder, FRAME, report

def record(seq, tick, kind=1):
    return FRAME.pack(b"HG", kind, 1, seq, tick, tick, 0)

def test_rtt():
    data = b"noise" + record(0xffffffff, 0xfffffff0) + record(0, 4) + record(2, 44) + record(0, 0, 12)
    decoder = Decoder()
    rows = [r for byte in data for r in decoder.feed(bytes([byte]))]
    assert [r["lost"] for r in rows] == [0, 0, 1, 0]
    assert [r["session"] for r in rows] == [0, 0, 0, 1]
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "events.jsonl"
        for i, row in enumerate(rows):
            row["host_ms"] = i * 5000
        rows.append(dict(name="mark", host_ms=5000))
        path.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf8")
        report(path)
        assert "40 ms" in path.with_suffix(".md").read_text(encoding="utf8")
        assert len((path.parent / "mark-001.csv").read_text(encoding="utf-8-sig").splitlines()) == 4
    print("PASS: RTT fragments, wrap, loss, restart, replay and F8 window")

if __name__ == "__main__":
    test_rtt()
