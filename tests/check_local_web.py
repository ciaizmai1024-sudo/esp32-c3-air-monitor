"""Check the embedded pages remain offline-usable and their scripts parse."""
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]
count = 0
for name in ("air_web.h", "history_page.h", "settings_page.h"):
    source = (root / name).read_text()
    for script in re.findall(r"<script>(.*?)</script>", source, re.S):
        subprocess.run(["node", "--check", "-"], input=script, text=True, check=True)
        count += 1
assert count == 6, f"Expected 6 embedded scripts, got {count}"
pages = (root / "air_web.h").read_text()
assert 'href="/history"' in pages and 'href="/ota"' in pages and 'href="/live"' in pages
assert "xhr.open('POST','/update')" in pages
assert "if(await readBoot()!==old)" in pages
assert "bootloader_random_enable()" in pages and "settings.authorize(request, read_only)" in pages
assert 'href="/access"' in pages and "own_browser_origin(request)" in pages
assert 'url == "/live" ? SETTINGS_PAGE' in pages and "url == \"/\" && !native_ui" in pages
assert 'url == "/air-settings"' in pages and "serve_device_settings" in pages
