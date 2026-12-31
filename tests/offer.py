"""Writes the note that tells the app about a new version:  offer.py <zip> <build number> <what's new> <folder>"""
import hashlib, json, pathlib, shutil, sys

zip_file, build, news, out = pathlib.Path(sys.argv[1]), int(sys.argv[2]), pathlib.Path(sys.argv[3]), pathlib.Path(sys.argv[4])
name = f"update-{build}.zip"          # a new name every time, so that an old copy on the way is never mistaken for it
shutil.copy(zip_file, out / name)
data = zip_file.read_bytes()
notes = [line.strip() for line in news.read_text(encoding="utf-8").splitlines() if line.strip()]
(out / "update.json").write_text(json.dumps({"build": build, "zip": name, "sha256": hashlib.sha256(data).hexdigest(), "size": len(data), "notes": notes}, indent=1), encoding="utf-8", newline="\n")
print("offering", name)
