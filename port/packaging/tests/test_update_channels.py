"""Exercise both packaged update checks with synthetic releases on loopback."""
import http.server
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest


PACKAGING = Path(__file__).resolve().parents[1]
GIT_BASH = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/bin/bash.exe"
BASH = str(GIT_BASH) if os.name == "nt" and GIT_BASH.exists() else shutil.which("bash")
POWERSHELL = shutil.which("powershell.exe") or shutil.which("pwsh")


def release(tag, *, draft=False, complete=True):
    names = ["Halo3-Windows-Portable.zip", "Halo3-x86_64.AppImage"]
    if complete:
        names += [name + ".sha256" for name in names]
    return dict(tag_name=tag, draft=draft, prerelease="-beta." in tag,
                assets=[dict(name=n, browser_download_url="https://invalid.example/" + n) for n in names])


class Feed(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.server.requests.append(self.path)
        body = json.dumps(self.server.pages.get(self.path)).encode()
        self.send_response(200 if self.path in self.server.pages else 404)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


class Channels(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.server = http.server.HTTPServer(("127.0.0.1", 0), Feed)
        self.server.requests = []
        self.server.pages = {
            "/stable": release("v0.20.4"),
            "/list": [release("v0.21.0-beta.25", draft=True),
                      release("v0.21.0-beta.26", complete=False),
                      release("v0.21.0-beta.9"), release("v0.21.0-beta.24")],
        }
        self.addCleanup(self.server.server_close)
        worker = threading.Thread(target=self.server.serve_forever, args=(0.05,))
        worker.start()
        self.addCleanup(worker.join)
        self.addCleanup(self.server.shutdown)
        base = "http://127.0.0.1:%s" % self.server.server_port
        self.env = dict(os.environ, HALO3_UPDATE_API_URL=base + "/stable",
                        HALO3_UPDATE_BETA_API_URL=base + "/list", HALO3_UPDATE_WEB_URL="",
                        HALO3_NO_UPDATE="1", RECOMPLAUNCHER="0", FLATPAK_ID="")

    def check(self, command, code, expect=""):
        self.server.requests.clear()
        result = subprocess.run(command, cwd=self.root, env=self.env, timeout=20, text=True, capture_output=True)
        self.assertEqual(result.returncode, code, (result.stdout, result.stderr))
        self.assertIn(expect, result.stdout)
        self.assertTrue(set(self.server.requests) <= {"/stable", "/list"})

    @unittest.skipUnless(POWERSHELL, "PowerShell required")
    def test_windows(self):
        cmd = [POWERSHELL, "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
               "-File", str(PACKAGING / "update-windows.ps1"), "-InstallDir", str(self.root),
               "-Report", "-CheckOnly", "-CurrentVersion", "v0.20.4"]
        self.check(cmd, 0)
        self.assertEqual(self.server.requests, ["/stable"])
        cmd += ["-Force"]
        self.check(cmd, 0, "BETA v0.21.0-beta.24")
        self.check(cmd + ["-Channel", "beta"], 20, "LATEST v0.21.0-beta.24")
        self.server.pages["/stable"] = release("v0.20.5")
        self.check(cmd, 20, "LATEST v0.20.5")
        self.assertEqual(self.server.requests, ["/stable"])
        self.server.pages["/stable"] = release("v0.20.4")
        self.server.pages.pop("/list")
        self.check(cmd, 0, "BETA_UNAVAILABLE")
        self.check(cmd + ["-Channel", "beta"], 11)
        self.server.pages["/stable"] = release("v0.21.4")
        self.check(cmd, 20, "LATEST v0.21.4")
        self.server.pages["/stable"] = {"tag_name": "oops"}
        self.check(cmd, 11)
        self.assertFalse(list(self.root.iterdir()))

    @unittest.skipUnless(BASH, "Bash required")
    def test_appimage(self):
        share = self.root / "usr/share/halo3"
        share.mkdir(parents=True)
        version = share / "VERSION"
        version.write_text("v0.20.4")
        app = self.root / "Halo3.AppImage"
        app.write_bytes(b"unchanged")
        self.env["APPIMAGE"] = "./Halo3.AppImage"
        (self.root / "AppRun").write_bytes((PACKAGING / "AppRun").read_bytes().replace(b"\r\n", b"\n"))
        cmd = [BASH, "./AppRun", "--check-channel"]
        self.check(cmd + ["release"], 22, "v0.21.0-beta.24")
        self.check(cmd + ["beta"], 20, "v0.21.0-beta.24")
        version.write_text("v0.20.3")
        self.check(cmd + ["release"], 20, "v0.20.4")
        version.write_text("v0.21.0-beta.24")
        self.check(cmd + ["beta"], 0)
        self.server.pages["/stable"] = release("v0.21.0")
        self.check(cmd + ["beta"], 20, "v0.21.0")
        self.server.pages["/stable"] = release("v0.20.4")
        version.write_text("v0.20.4")
        if shutil.which("flock"):
            self.check([BASH, "./AppRun", "--follow", "release"], 0)
            self.assertEqual(self.server.requests, ["/stable"])
        self.server.pages.pop("/list")
        self.check(cmd + ["release"], 23)
        self.check(cmd + ["beta"], 1)
        self.server.pages["/stable"] = release("v0.21.4")
        self.check(cmd + ["release"], 20, "v0.21.4")
        self.assertEqual(app.read_bytes(), b"unchanged")
        self.assertFalse((self.root / "launcher.ini").exists())


if __name__ == "__main__":
    unittest.main()
