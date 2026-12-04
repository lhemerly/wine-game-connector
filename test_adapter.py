import pathlib
import random
import subprocess
import unittest

FIXTURE = pathlib.Path("fixtures/asymmetric.sash").read_bytes()
SEP = "<|action_sep|>"

def wire(dx=0, dy=0, wheel=0, slices=None):
    return ("<|action_start|>" + SEP.join(
        [f"{dx} {dy} {wheel}", *(slices if slices is not None else [""] * 6)]
    ) + "<|action_end|>").encode()

def invoke(data=FIXTURE, argv=(), env=None):
    return subprocess.run(["./wine-input-adapter", *argv], input=data,
                          capture_output=True, check=False, env=env, timeout=5)

def trace(data):
    r = invoke(data, ["--dry-run"])
    if r.returncode:
        raise AssertionError(r.stderr)
    lines = r.stdout.decode().splitlines()
    return [tuple(map(int, line.split(","))) for line in lines[2:]]

class Adapter(unittest.TestCase):
    def test_default_is_dry(self):
        self.assertEqual(invoke().stdout, invoke(argv=["--dry-run"]).stdout)
        self.assertEqual(invoke().returncode, 0)

    def test_signed_motion_totals(self):
        rng = random.Random(42)
        cases = [(-7, 11, -2), (1024, -1024, 12), (-1024, 1024, -12)]
        cases += [(rng.randint(-1024, 1024), rng.randint(-1024, 1024),
                   rng.randint(-12, 12)) for _ in range(80)]
        for expected in cases:
            rows = trace(wire(*expected))
            self.assertEqual(tuple(sum(v for _, t, c, v in rows if t == 2 and c == axis)
                                   for axis in [0, 1, 8]), expected)

    def test_button_edges_and_holds(self):
        rows = trace(FIXTURE)
        self.assertEqual([(t,c,v) for t,k,c,v in rows if k == 1], [
            (33_333_333, 273, 1), (66_666_666, 17, 1),
            (100_000_000, 17, 0), (133_333_333, 273, 0)
        ])

    def test_releases_at_turn_end(self):
        rows = trace(wire(slices=["W RB"] * 6))
        self.assertEqual([(t,c,v) for t,k,c,v in rows if k == 1], [
            (0, 17, 1), (0, 273, 1), (200_000_000, 17, 0), (200_000_000, 273, 0)
        ])

    def test_idle_is_silent(self):
        self.assertEqual(trace(wire()), [])

    def test_rejects_invalid_before_emitting(self):
        for invalid in [b"", FIXTURE.replace(b"RB W", b"RB RB"), wire(dy=-1025),
                        wire(wheel=13), FIXTURE.replace(b"RB W", b"NoSuchKeyName F4"),
                        FIXTURE.replace(SEP.encode(), b"", 1), FIXTURE+b"\0",
                        FIXTURE+b"x", FIXTURE*40]:
            r=invoke(invalid)
            self.assertEqual(r.returncode, 2)
            self.assertEqual(r.stdout, b"")

    def test_extended_names_and_raw_codes(self):
        rows = trace(wire(slices=["1 Tab F5 Shift_R code:24", "", "", "", "", ""]))
        self.assertEqual([(t, c, v) for n, t, c, v in rows if n == 0 and t in (3,4)], [
            (3,49,1), (3,65289,1), (3,65474,1), (3,65506,1), (4,24,1)
        ])
        self.assertEqual(sum(1 for _, t, _, v in rows if t in (3,4) and v == 0), 5)

    def test_key_alias_and_raw_code_validation(self):
        for token in ("W w", "Enter Return", "code:7", "code:256", "code:22oops", "not_a_keysym"):
            self.assertEqual(invoke(wire(slices=[token] + [""]*5)).returncode, 2)

    def test_more_than_thirty_two_keys(self):
        tokens = " ".join(f"code:{8+i}" for i in range(64))
        rows = trace(wire(slices=[tokens]+[""]*5))
        self.assertEqual(sum(1 for _, t, _, v in rows if t == 4 and v == 1), 64)

    def test_x11_rejects_unavailable_target(self):
        r = invoke(argv=["--x11", ":65535", "0x1", "Fixture"])
        self.assertEqual(r.returncode, 1)
        self.assertEqual(r.stdout, b"")

    def test_x11_parser_rejects_before_opening_display(self):
        r = invoke(b"malformed", ["--x11", ":65535", "0x1", "Fixture"])
        self.assertEqual(r.returncode, 2)
        self.assertIn(b"Invalid or unsupported SASH action", r.stderr)

    def test_does_not_offer_seat_wide_input(self):
        r = invoke(argv=["--live-isolated-x11", "0x456"])
        self.assertEqual(r.returncode, 2)
        self.assertEqual(r.stdout, b"")
        self.assertIn(b"--dry-run", r.stderr)

if __name__=="__main__":
    unittest.main()
