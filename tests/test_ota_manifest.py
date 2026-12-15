import hashlib
import tempfile
import unittest
from pathlib import Path

from scripts.ota_manifest import BINARY, MANIFEST, make_release


class ManifestTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        folder = Path(self.temp.name)
        self.firmware, self.out = folder / "src.bin", folder / "dist"
        image = bytearray(512)
        image[0], image[12:14], image[32:36] = 0xE9, b"\x05\x00", b"\x32\x54\xcd\xab"
        self.firmware.write_bytes(image)

    def test_release_hashes_point_to_exact_app(self):
        x = make_release("v1.2.3", self.firmware, self.out)
        ota = x["builds"][0]["ota"]
        blob = self.firmware.read_bytes()
        self.assertEqual((self.out / BINARY).read_bytes(), blob)
        self.assertEqual(ota["md5"], hashlib.md5(blob, usedforsecurity=False).hexdigest())
        self.assertTrue(ota["path"].endswith(f"/v1.2.3/{BINARY}"))
        self.assertEqual(x["version"], "1.2.3")
        self.assertTrue((self.out / MANIFEST).is_file())
        self.assertEqual((self.out / "SHA256SUMS").read_text(),
                         f"{hashlib.sha256(blob).hexdigest()}  {BINARY}\n")

    def test_bad_tags_and_images_fail_closed(self):
        for tag in ("v1.2.3-beta.1", "1.2.3", "v01.2.3", "v1.2.3\n"):
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                make_release(tag, self.firmware, self.out)
        for offset in (0, 12, 32):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                image = bytearray(self.firmware.read_bytes())
                image[offset] = 0
                bad = self.firmware.with_name("bad.bin")
                bad.write_bytes(image)
                make_release("v1.2.3", bad, self.out)
        self.assertFalse(self.out.exists())
