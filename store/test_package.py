"""Independent tests for packaging logic. No Apple signing credentials required."""
import datetime
from pathlib import Path
import plistlib
import tempfile
import unittest
import zipfile

import package as store


class PackageTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)
        self.team = "ABCDE12345"
        self.profile = dict(TeamIdentifier=[self.team], ApplicationIdentifierPrefix=["PREFIX1234"],
                            ExpirationDate=datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None) + datetime.timedelta(days=1),
                            Entitlements={store.TEAM_KEY: self.team,
                                          store.APP_KEY: "PREFIX1234." + store.BUNDLE})

    def test_profile(self):
        ent = store.profile_values(self.profile, self.team)
        self.assertTrue(all(ent[key] for key in store.GRANTS))
        self.assertEqual(ent[store.APP_KEY], "PREFIX1234." + store.BUNDLE)
        self.assertNotIn("com.apple.security.get-task-allow", ent)

    def test_rejections(self):
        for change in ({"TeamIdentifier": ["OTHER"]}, {"ExpirationDate": datetime.datetime(2000, 1, 1)},
                       {"ProvisionedDevices": ["test"]}, {"ProvisionsAllDevices": True}):
            with self.assertRaises(ValueError):
                store.profile_values(dict(self.profile, **change), self.team)
        self.profile["Entitlements"][store.APP_KEY] = "PREFIX1234.*"
        with self.assertRaises(ValueError):
            store.profile_values(self.profile, self.team)

    def test_build(self):
        self.assertEqual(store.reserve(self.base, ""), "1")
        self.assertEqual(store.reserve(self.base, "28"), "28")
        self.assertEqual(store.reserve(self.base, ""), "29")
        for invalid in ("29", "0", "abc", "100000000"):
            with self.assertRaises(ValueError):
                store.reserve(self.base, invalid)
        self.assertEqual(store.reserve(self.base, ""), "30")

    def test_nested(self):
        framework = self.base / "Frameworks" / "Kit.framework"
        framework.mkdir(parents=True)
        lib = framework / "support.dylib"
        lib.touch()
        (framework / "alias.dylib").symlink_to(lib)
        self.assertEqual(store.nested(self.base), [lib, framework])

    def test_resources(self):
        policy = plistlib.loads((store.ROOT / "PrivacyInfo.xcprivacy").read_bytes())
        self.assertFalse(policy["NSPrivacyTracking"])
        with zipfile.ZipFile(store.ROOT.parent / "docs/store/Review.3mf") as archive:
            self.assertIsNone(archive.testzip())
            self.assertEqual(archive.read("3D/3dmodel.model").count(b'<object '), 5)


if __name__ == "__main__":
    unittest.main()
