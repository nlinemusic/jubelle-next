"""No historical builder, blind package or real key needed."""
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools/blindset"))
import seedseal


class Seals(unittest.TestCase):
    def test_private_only(self):
        def fake(_, seed):
            body = str(seed)
            sha = hashlib.sha256(body.encode()).hexdigest()
            return {"SEALED.md": f"- Builder seed: {seed}\n--seed {seed}\n{sha}\n",
                    "fixture": "synthetic"}, None, body, sha

        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "repo"
            out = root / "public"
            key = Path(temp) / "private"
            files = {}
            seedseal.publish(fake, lambda rows, _: files.update(rows), "", out, key, root)
            self.assertNotIn(key.read_text(), str(files))
            self.assertIn("Builder seed SHA-256", files["SEALED.md"])
            self.assertIn(hashlib.sha256(key.read_bytes()).hexdigest(), files["SEALED.md"])
            with self.assertRaises(FileExistsError):
                seedseal.publish(fake, None, "", out, key, root)
            for target in (root / "private", out / "private"):
                with self.assertRaises(ValueError):
                    seedseal.publish(fake, None, "", out, target, root)

    def test_other_paths(self):
        seed = (1 << 255) + 19
        for extra in ({str(seed): ""}, {"item": str(seed)}, {"item": format(seed, "x")}, {"../x": ""}):
            with self.assertRaises(ValueError):
                seedseal.public_files({"SEALED.md": f"- Builder seed: {seed}", **extra}, seed)
        with self.assertRaises(ValueError):
            seedseal.public_files({}, 11)
