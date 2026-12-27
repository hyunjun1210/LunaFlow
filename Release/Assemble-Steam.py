"""Build a local Steam review kit from verified Windows releases, renders and final media.

python Release/Assemble-Steam.py path/to/candidate
Requires Python 3.10+ and FFmpeg. Set FFMPEG to its path if needed.
Only explicitly listed content enters the ZIP. No Steam login or network access.
"""
import argparse
import hashlib
import html
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import subprocess
import zipfile

BASE = Path(__file__).resolve().parent / "Steam"
FFMPEG = os.environ.get("FFMPEG", "ffmpeg")
ART = {
    "Store/Header_920x430.png": "상점 헤더",
    "Store/Small_462x174.png": "소형 캡슐",
    "Store/Main_1232x706.png": "메인 캡슐",
    "Store/Vertical_748x896.png": "세로 캡슐",
    "Store/Background_1438x810.png": "상점 배경",
    "Social/Share_1600x900.png": "공유 이미지",
    "Library/Header_920x430.png": "라이브러리 헤더",
    "Library/Capsule_600x900.png": "라이브러리 캡슐",
    "Library/Hero_3840x1240.png": "라이브러리 배경",
    "Library/Logo_1280x228.png": "투명 로고",
    "Icons/App_184x184.jpg": "앱 아이콘",
    "Icons/Shortcut_256x256.png": "바로 가기",
}
GUIDES = ("Launch.json", "Launch.ko.md", "New-SteamPreview.ps1", "Store.en.txt", "Store.ko.txt",
          "Demo.txt", "Review.en.txt", "Promotion.ko.md", "Valve-question.en.txt")
SHOTS = ["motion", "rig", "ik", "effects", "preview", "unity"]


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as src:
        for chunk in iter(lambda: src.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def ff(*args):
    return subprocess.run([FFMPEG, "-hide_banner", "-nostdin", "-xerror", *map(str, args)],
                          check=True, capture_output=True, text=True, encoding="utf-8", errors="replace")


def picture(path, width, height):
    with path.open("rb") as stream:
        head = stream.read(26)
    if path.suffix == ".png":
        require(head[:8] == b"\x89PNG\r\n\x1a\n" and head[12:16] == b"IHDR", f"Invalid PNG {path}")
        require(struct.unpack(">II", head[16:24]) == (width, height), f"Wrong size {path}")
        if path.name.startswith("Logo_"):
            require(head[25] in (4, 6), "Library logo needs an alpha channel")
    else:
        require(head[:2] == b"\xff\xd8", f"Invalid JPEG {path}")
        tags = ff("-i", path, "-frames:v", 1, "-f", "null", "-").stderr
        require(f"{width}x{height}" in tags, f"Wrong size {path}")


def movie(path, poster, vertical):
    width, height, seconds, frame = (1080, 1920, 15, 24) if vertical else (1920, 1080, 30, 80)
    scan = ff("-i", path, "-map", "0:v:0", "-map", "0:a:0", "-nostats",
              "-progress", "pipe:1", "-f", "null", "-")
    report = scan.stderr.split("Stream mapping:")[0]
    frames = re.findall(r"(?m)^frame=(\d+)", scan.stdout)
    require(frames and int(frames[-1]) == seconds * 30, f"Frame count {path}")
    for part in (f"Duration: 00:00:{seconds:02d}.00", "Video: h264", "yuv420p", f"{width}x{height}",
                 "30 fps", "Audio: aac", "48000 Hz", "stereo"):
        require(part in report, f"Missing {part} in {path.name}")
    ff("-loglevel", "error", "-y", "-i", path, "-vf", rf"select=eq(n\,{frame})", "-frames:v", 1, poster)
    picture(poster, width, height)
    print(f"PASS {path.name}, {frames[-1]} frames, AAC stereo", flush=True)
    return ff("-loglevel", "error", "-i", path, "-map", "0:a:0", "-f", "hash", "-hash", "sha256", "-").stdout.strip()


def check_build(path, config, edition):
    entry = config[edition]
    folder = entry["folder"]
    with zipfile.ZipFile(path) as src:
        require(src.testzip() is None, f"CRC error {path}")
        members = [item.filename.replace("\\", "/") for item in src.infolist()]
        require(len(members) == len(set(name.casefold() for name in members)), "Duplicate build entry")
        names = []
        for item, name in zip(src.infolist(), members):
            p = PurePosixPath(name)
            require(not p.is_absolute() and p.parts[0] == folder and ".." not in p.parts and ":" not in name,
                    f"Invalid build path {name}")
            require(item.file_size > 0 and not re.search(
                r"settings|\.env$|\.pdb$|\.fbx$|\.dll$|\.ps1$|\.py$|\.log$|\.secret$|/Characters/|/Tracker/|/Tests/",
                name, re.I), f"Unexpected release item {name}")
            names.append(name[len(folder) + 1:])
        require(set(x for x in names if x.lower().endswith(".exe")) == {entry["executable"], "LunaFlowAgent.exe"},
                "Wrong edition")
        require(len(names) == (63 if edition == "full" else 61), "Review the fixed release inventory")
        package = src.read(src.infolist()[names.index("LunaFlow-Unity/package.json")])
        require(json.loads(package)["version"] == config["version"], "Package version mismatch")
        for necessary in ("Start Here.txt", "Start Here.ko.txt", "Third-party notices.md", "Connections.md",
                          "LunaFlow-Unity/Samples~/AnimatedSample/Courier.lunaflow"):
            require(necessary in names, f"Missing {necessary}")
        print(f"PASS {folder}, {len(names)} files", flush=True)
        return {name: hashlib.sha256(src.read(item)).digest()
                for item, name in zip(src.infolist(), names) if name.startswith("LunaFlow-Unity/")}


def write_bundle(bundle, entries):
    temp = bundle.with_suffix(".building.zip")
    with zipfile.ZipFile(temp, "w", compression=zipfile.ZIP_STORED) as archive:
        for name, source in sorted(entries.items()):
            archive.write(source, f"{bundle.stem}/{name}")
    with zipfile.ZipFile(temp, "r") as archive:
        require(archive.testzip() is None and len(archive.namelist()) == len(entries), "Bad kit ZIP")
    temp.replace(bundle)
    digest = sha(bundle)
    bundle.with_suffix(".zip.sha256").write_text(digest + "  " + bundle.name + "\n", encoding="ascii")
    print(f"PASS {bundle.name}, {len(entries)} files, SHA256 {digest}")


def read_guide(path):
    """Render the headings, links, lists and code used in the two curated team guides."""
    doc = ['<!doctype html><html lang="ko"><meta charset="utf-8">',
           '<meta name="viewport" content="width=device-width,initial-scale=1">',
           '<title>LunaFlow · ' + html.escape(path.stem) + '</title>',
           '<style>body{background:#0a1019;color:#cfdae5;font:16px/1.8 "Segoe UI","Malgun Gothic",sans-serif;'
           'max-width:830px;margin:auto;padding:40px 5% 90px;word-break:keep-all;overflow-wrap:anywhere}'
           'a{color:#87ebd9;text-underline-offset:4px}h1,h2,h3,b,strong{color:white;line-height:1.4}'
           'h1{font-size:32px}h2{margin-top:40px;font-size:24px}li{margin:9px 0}ol,ul{padding-left:22px}'
           'pre,code{background:#172434;white-space:pre-wrap;color:#a2f1df}pre{padding:18px;border-radius:8px}'
           'table{border-collapse:collapse;width:100%;font-size:15px}td,th{padding:9px 12px;text-align:left;'
           'border-bottom:1px solid #34414c}th{background:#172434}tr td:first-child{color:#fff;width:30%}'
           '</style><body><a href="../index.html">← 출시 자료</a>']

    def inline(text):
        text = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", html.escape(text))
        text = re.sub(r"\x60([^\x60]+)\x60", r"<code>\1</code>", text)

        def link(match):
            label, dest = match.groups()
            if dest in ("Promotion.ko.md", "Launch.ko.md"):
                dest = dest[:-2] + "html"
            require(dest.startswith("https://") or (re.fullmatch(r"[A-Za-z0-9.-]+", dest)
                    and (path.parent / dest).is_file()), f"Unknown guide link {dest}")
            return f'<a href="{dest}">{label}</a>'
        return re.sub(r"\[([^]]+)\]\(([^)]+)\)", link, text)

    block = ""
    fence = chr(96) * 3
    for line in path.read_text("utf-8").splitlines() + [""]:
        if block == "pre":
            if line.startswith(fence):
                doc.append("</pre>")
                block = ""
            else:
                doc.append(html.escape(line))
            continue
        kind = ("table" if line.startswith("|") else "ol" if re.match(r"^\d+\. ", line)
                else "ul" if line.startswith("- ") else "pre" if line.startswith(fence) else "")
        first = kind != block
        if first:
            if block:
                doc.append(f"</{block}>")
            if kind:
                doc.append(f"<{kind}>")
            block = kind
        if not line or kind == "pre":
            continue
        if kind == "table":
            if not line.startswith("| ---"):
                cell = "th" if first else "td"
                doc.append("<tr>" + "".join(f"<{cell}>{inline(s.strip())}</{cell}>" for s in line[1:-1].split("|")) + "</tr>")
        elif kind:
            doc.append("<li>" + inline(line.split(" ", 1)[1]) + "</li>")
        elif line.startswith("#"):
            depth = len(line) - len(line.lstrip("#"))
            doc.append(f"<h{depth}>" + inline(line[depth:].strip()) + f"</h{depth}>")
        else:
            doc.append("<p>" + inline(line) + "</p>")
    return "\n".join(doc + ['</body></html>'])


def assemble(root):
    root = root.resolve(strict=True)
    config = json.loads((BASE / "Launch.json").read_text("utf-8"))
    full = config["full"]
    require(config["version"] == "0.2.0" and config["status"] == "local-draft", "Review release metadata and QA record")
    require((full["country"], full["currency"], full["basePrice"], full["launchPrice"],
             full["launchDiscountPercent"], config["demo"]["price"]) == ("KR", "KRW", 9900, 9900, 0, 0),
            "Confirm the Korean launch price and update the guide before changing it")
    files = set()
    data = {"art": []}

    def take(name):
        file = root / name
        require(file.is_file() and file.stat().st_size and file.resolve().is_relative_to(root) and not file.is_symlink(),
                f"Required asset missing or unsafe {name}")
        files.add(name)
        return file

    for folder in ("Publishing", "Review"):
        dest = root / folder
        dest.mkdir(exist_ok=True)
        require(dest.resolve().is_relative_to(root), "Invalid output folder")
    sizes, imports = {}, []
    for edition in ("full", "demo"):
        build = take("Builds/" + config[edition]["folder"] + ".zip")
        imports.append(check_build(build, config, edition))
        sizes[edition] = f"{build.stat().st_size/1e6:.1f}"
    require(len(imports[0]) == 33 and imports[0] == imports[1], "Unity integration differs between editions")
    for path, title in ART.items():
        w, h = map(int, re.search(r"_(\d+)x(\d+)\.", path).groups())
        picture(take(path), w, h)
        data["art"].append([path, title, f"{w} × {h}"])
    picture(take("Review/Artwork.png"), 1504, 1150)
    with take("Icons/LunaFlow.ico").open("rb") as icon:
        require(icon.read(4) == b"\0\0\1\0", "Invalid icon")
    for name in GUIDES:
        dest = "Publishing/" + name
        shutil.copyfile(BASE / name, root / dest)
        take(dest)
    for title in ("Promotion", "Launch"):
        dest = f"Publishing/{title}.ko.html"
        (root / dest).write_text(read_guide(root / f"Publishing/{title}.ko.md"), encoding="utf-8")
        take(dest)
    shutil.copyfile(BASE / "QA.ko.txt", root / "Review/QA.ko.txt")
    take("Review/QA.ko.txt")
    sound = {}
    for lang, locale in (("EN", "english"), ("KO", "koreana")):
        shots = []
        for i, name in enumerate(SHOTS, 1):
            path = f"Screenshots/{locale}/{i:02d}-{name}_{locale}.png"
            picture(take(path), 1920, 1080)
            shots.append(path)
        for vertical in (False, True):
            path = f"Social/LunaFlow-Short-{lang}.mp4" if vertical else f"Trailers/LunaFlow-{lang}.mp4"
            poster = f"Review/Short-{lang}.png" if vertical else f"Trailers/Poster-{lang}.png"
            audio = movie(take(path), root / poster, vertical)
            require(audio.startswith("SHA256=") and audio == sound.setdefault(vertical, audio), "Localized audio differs")
            take(poster)
        store = (root / "Publishing" / f"Store.{lang.lower()}.txt").read_text(encoding="utf-8").strip()
        parts = re.split(r"\n\s*\n", store, maxsplit=4)
        require(len(parts) == 5 and 1 <= len(parts[2]) <= 300, "Review short description")
        require("9900" not in store and "9,900" not in store and "http" not in store, "Review public store copy")
        data[lang] = {"short": parts[2], "body": parts[4], "shots": shots}
    page = (BASE / "Review.template.html").read_text("utf-8")
    for key, value in {"VERSION": config["version"], "PRICE": f"{full['launchPrice']:,}",
                       "FULL": sizes["full"], "DEMO": sizes["demo"],
                       "DATA": json.dumps(data, ensure_ascii=False).replace("<", "\\u003c")}.items():
        page = page.replace(f"%%{key}%%", value)
    require("%%" not in page, "Unfilled field")
    (root / "index.html").write_text(page, encoding="utf-8")
    take("index.html")
    manifest = "".join(f"{sha(root / name)}  {name}\n" for name in sorted(files))
    (root / "SHA256SUMS.txt").write_text(manifest, encoding="utf-8")
    take("SHA256SUMS.txt")
    for link in re.findall(r'(?:href|src)="([^"]+)"', page.partition("<script>")[0]):
        require(link.startswith("#") or link in files, f"Unknown review link {link}")

    write_bundle(root.parent / "LunaFlow-Steam-Kit.zip", {name: root / name for name in files})

    # Press distribution is a separate, positive list. Never include the publisher's ZIPs.
    media = {name: root / name for name in files if name.startswith("Screenshots/")}
    for name in ("Library/Logo_1280x228.png", "Store/Header_920x430.png", "Social/Share_1600x900.png"):
        media[name] = root / name
    media["Overview.txt"] = BASE / "Overview.txt"
    for language in ("EN", "KO"):
        for stem in ("LunaFlow-", "LunaFlow-Short-"):
            name = f"{stem}{language}.mp4"
            movie_file = BASE.parent / "Preview" / name
            ff("-v", "error", "-i", movie_file, "-map", "0:v:0", "-map", "0:a:0", "-f", "null", "-")
            media["Video/" + name] = movie_file
    require(all(src.suffix in (".mp4", ".png", ".txt") for src in media.values()), "Unexpected press item")
    write_bundle(root.parent / "LunaFlow-Promo.zip", media)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path)
    try:
        assemble(parser.parse_args().candidate)
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.stderr[-1500:]) from error
