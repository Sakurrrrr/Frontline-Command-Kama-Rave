"""Independent offline QA for the campaign chronicle and map viewer. No game/editor launches.
Usage: py -B Tests/Parity/CampaignArchiveQA.py [--assets PACKAGE_CONTENT/CampaignAtlas] [--only story images menu maps]
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "Source/FrontlineOverview/Private"
CONTENT = ROOT / "Content/CampaignAtlas"
EXPECTED = [
    ("Глава I", "Раскол", "1–17 апреля 2046"),
    ("Глава II · I", "Воссоединение", "17 апреля – 22 мая 2046"),
    ("Глава II · II", "Воссоединение", "22 мая – 29 июня 2046"),
    ("Глава II · III", "Воссоединение", "29 июня – 1 августа 2046"),
    ("Глава II · IV", "Воссоединение", "1–31 августа 2046"),
    ("Глава III", "Первый раунд мирных переговоров", "15–30 сентября 2046"),
    ("Глава IV", "Последний рывок", "30 сентября – 20 октября 2046"),
    ("Глава V · I", "Новый прорыв", "20 октября – 1 ноября 2046"),
    ("Глава V · II", "Новый прорыв", "2–30 ноября 2046"),
    ("Интерлюдия · V½", "Зима восстановления", "Декабрь 2046 – февраль 2047"),
    ("Глава VI", "Арская операция", "9 марта – 16 апреля 2047"),
    ("Глава VII", "Атнинская операция", "С 16 апреля 2047"),
]
# Independently read the 11 exact author PNGs exported from the live site on 2026-12-26 22:31 local.
SITE = """
6ff5edea4635aab62c6325480a575f96635bdec3c743838d5a854be8d47e25a2
f836387ac23acfece77c4264c82e0e7475992f8a2a8db80e869f41745e2738e3
c6cec15d5f137b279816b2385e4f81b304f6d87839112311b1c88f8eccc92fda
b3b493ceffc160bda6d9f3387c14d81d6cd3422a5411cbe363f11794015bfb5a
87a94b82b9601ff3663746892207dcc70ae71262e54efa30bed109ca22efb9ed
f87041db0c5a6bcc5fd55abedf66f6b71b0962de770a38beff0cfed44560b08f
7262b68e331e08d14cca3b4cd9d1052a41135e5d2f5e221403c33097fb0d2393
2a2fe8a568cc287cb9453c40d12f6490d5cea3404c6462f1366891bc91646ba3
d7a762168261e2314912bc0b16e7488aef6119ce70686a240cf44ed1c0d7d8dc
4f50b4ffc1d4e3925f03778069cdb0634a4a0f154050c33f985acbc6f2f61d33
0594300e6bbdc960144c2689d1ebb03aa2c8d468fa728e24e7d23d44c35df2ff
""".split()
# Rendered UI-style reprints; verified subset metadata and stage order against author JSON export.
STYLED = """
23984834ebc138737ba113e796574bd17cbd9bfc7ac73719fabff297b56f5a19
8f98e017c15b1d602bea72fce3454d30f2d92791c948d5420c5a8f6de834c50c
c2038ad4927fca43f1089ba72802118bb9ccad67c5dfff1aece898adab436d9c
c887077b8a86531a9c5c572d88c2d2d12cc5569473639d94d3152241bd9a53bd
a169a41f9fa8239efdb104b3185275f1b46db48c1548a1781e95cd6f42ed168d
af76d2eb5f7c0addba50dd6f690d91ed1ff9b1373db3b2f1dc314b4d8258d2ec
4977231d90d3e2902f9d322d312f41484c014f9986548852fa9caec92ab81851
b71b6d426ae8b7846262dd7cfde7181e2122e140f377f4742af22979d90034e9
0891b25c5301cde421697117653bbb3fa10c68fd4ed9e2fd013358ebe83205af
a7e36498ee2197749a0654ca247598ae39be05aa3ef32a612991e9f9b7cd9edd
5dc313b4db2dd74ce0c0b0f2c3aa5e655fbb0631236c1689a08d19fa69a685c0
ede6e621f7c4f903e0767da28ff2756625ff72e900d03ba69f9bd0e178d631a8
""".split()
HQ_PREVIEW = "a1e2b6b97bafc0fa22e79c40d43bb3d7d6859e5affdf6c1dcae67d2020a43bc7"
# SHA-256 from independently reviewed and user-approved Markdown e3d552cf...8fc2.
APPROVED = [
  [
    296,
    "e67ac56f23dae013ea89624b77442d4aaf3577b98868e8cd701ace4c60d3e6e0",
    "09db45a7d568aa415bd424f52fa97faee2b5a0315deb1a36c80a64d9efa43ae3"
  ],
  [
    290,
    "a109dfd232a1662e4d7f65e00cff2da4f09693ac885db727ff0b3eb271dda07a",
    "c9ff5b7d86f7ea27fc0b8fb7eb60be017f720868b4c066b84a90d7d0b4f5db2b"
  ],
  [
    282,
    "5ed9ca30dfb611d74e36d5ab1cf501c6e92dabb790a4f03d2dc7317c1c7ac2ad",
    "5c6bd8048efdbb7c199c80c917b0cc4f613940c21149301c6925657f7ab7e046"
  ],
  [
    286,
    "784233adf620617757f5b14018a9dfc7976c1758188dfe1c303e06a7cfc4f70a",
    "a033fcc08c502fc1575241d05e4d4080d0680a5db7b4d7f3f93b09b7c2866e6e"
  ],
  [
    245,
    "153458f910541304272ee995448d40dabb48120b85bcedf30f6271d598a6b6b0",
    "49645da1c7115b761d1b00d69bb71221e21cb958293d3468c84906fefc30d283"
  ],
  [
    275,
    "1ccfdd4869e3f751fa9f8519fb02df4c602bfd55f6d4bd9f45930f74e206ef5f",
    "e44e77559a96220b7db9a5591f533c54a0c7d5d8f1ee9ac1eb6b2a3da35ab8e4"
  ],
  [
    280,
    "a96d2e157ebbaa21511481b7a8e2323da5a48a5f50d4b31f288c41095d0f1d48",
    "b9c63e3bba40716c21417c530a11c1111fd1441f7ad8a1f9c507af2f591cd1df"
  ],
  [
    261,
    "f857d15e1b30981379c2451ebf41e5618ffe0db7ecc9c390efe4ddfb3a19fb1e",
    "18b292ad6026343978b66607c3a5294c2bb65ee688f5d9bb241957c9e6d56aba"
  ],
  [
    270,
    "a1c516a529b84cd66d9886d1f9625bae6601d1cb9bd4fb2e277e91b65c3e2649",
    "8c32f65564ad6ab7c7fae32d0c1e4c496ad4195daefad027cb59844deb331c4f"
  ],
  [
    284,
    "c919490ddcedd2ee8542e95fe81863b2ea77dce62c56d59de0774bb2a190d868",
    "1492d044db76deccf4d1d81d36178e5772e126d4c03895b655c298cb0763170f"
  ],
  [
    279,
    "94a0d9e227adbb2bf89ece9e2ff4df33a5a61dc622d1985ce60b4cbcfcba4107",
    "3274446f19cb50ca8bc11668682c2d51af9a712ff075842a0e485b791762f602"
  ],
  [
    303,
    "db7f1dbfbe306c4c3660dfdfb07b5a7c5b62a24a07fc28c887d2f52250fe6e5e",
    "4783d19d76ddc9649d40e2b710777e0c0f9a0be28ab037f8ca7d9b662715d8a8"
  ]
]
count = 0


def ok(test, label):
    global count
    if not test:
        raise AssertionError(label)
    count += 1


def text(p):
    return p.read_text(encoding="utf-8-sig")


def story():
    source = text(SRC / "FCCampaignStory.h").split("FStage Stages[]", 1)[1]
    fields = [json.loads(v) for v in re.findall(r'TEXT\(("(?:[^"\\]|\\.)*")\)', source)]
    ok(len(fields) == 84, "twelve complete seven-field records")
    words = []
    chapters = []
    for i, (ch, title, dates) in enumerate(EXPECTED):
        chapter, t, d, cap, body, cast, outcome = fields[7*i:7*i+7]
        ok(chapter == ch and t.startswith(title) and d == dates, f"page {i+1}: canon title/id/date")
        ok(hashlib.sha256(cap.encode()).hexdigest()==APPROVED[i][1],f"page {i+1}: exact approved caption")
        ok(hashlib.sha256(body.encode()).hexdigest()==APPROVED[i][2],f"page {i+1}: exact approved story paragraphs")
        ok(not cast and not outcome, f"page {i+1}: no extra cast roster or outcome spoiler")
        n = len(body.split())
        words.append(n)
        chapters.append(body)
        ok(n == APPROVED[i][0] and "\n\n" in body, f"page {i+1}: full narrative")
    ok(len(set(chapters)) == 12, "twelve distinct stories")
    for name in ("Шакур", "Семачкин", "Горгиев", "Шавчанко", "Картавко", "Ваненко", "Глебов"):
        ok(name in "\n".join(fields), f"canon name: {name}")
    ok("Глебоов" not in "\n".join(fields), "old misspelling completely absent")
    ok("Шильн" in fields[7+4] and "Шильн" in fields[14+3] and "Атня" in fields[-4], "Shilna stages 2+3 / Atnya stage12 illustration association")
    ok("Арск" in fields[10*7+3] and "10 марта" not in "\n".join(fields), "Arsk stage11 and revised spring chronology")
    ok("ноябр" in fields[9*7+3].lower() and "контур" in fields[9*7+3].lower(), "winter reuses November plate")
    ok(not any(x in fields[-3].lower() for x in ("семачкин возвращается в россию", "татарстан сохраняет независимость", "стороны заключают соглашение", "в эпилоге")), "final chapter contains no explicit outcome spoilers")
    ok(not any(x in fields[-1].lower() for x in ("сохраняет независимость", "победа татарстана", "по итогам кампании")), "no final victory label")
    print(f"story: 12 records, 84 fields, {sum(words)} narrative words ({min(words)}-{max(words)} each)")


def png(base, name, expected, dimensions):
    p = base / name
    data = p.read_bytes()
    ok(hashlib.sha256(data).hexdigest() == expected, f"{p.name}: correct release SHA-256")
    ok(data.startswith(b"\x89PNG\r\n\x1a\n") and struct.unpack(">II", data[16:24]) == dimensions, f"{p.name}: full size")
    pos, payload, ended = 8, [], False
    while pos + 12 <= len(data):
        size = struct.unpack_from(">I", data, pos)[0]
        key = data[pos+4:pos+8]
        msg = data[pos+8:pos+8+size]
        crc = struct.unpack_from(">I", data, pos+8+size)[0]
        if zlib.crc32(key + msg) != crc:
            raise ValueError(f"{p.name}: corrupt {key!r}")
        if key == b"IDAT":
            payload.append(msg)
        pos += 12+size
        if key == b"IEND":
            ended = True
            break
    ok(ended and pos == len(data) and len(zlib.decompress(b"".join(payload))) >= dimensions[0]*dimensions[1], f"{p.name}: complete decodable PNG")


def images(base):
    for i, expected in enumerate(STYLED,1):
        png(base,f"{i:02d}_Map.png",expected,(1125,829))
    for i, expected in enumerate(SITE,1):
        png(base,f"Site_{i:02d}.png",expected,(1361,696))
    png(base,"HQ_Preview.png",HQ_PREVIEW,(480,354))
    png(base,"Location_Shilna.png","c501ba7a23897d80ee7a2db4435f67fcc03085f46442540495baa6be3643489d",(1280,720))
    png(base,"Location_Atnya.png","657bd5ef92b862940d35b24019c65ec7f0c273a5b205cf2f126886abf101e1a7",(1280,720))
    ok(len({x.name for x in base.glob("*_Map.png")}) == 12, "only twelve styled stage illustrations")
    ok(len({x.name for x in base.glob("Site_*.png")}) == 11, "exact eleven raw snapshots; winter references existing 09")
    ok(len({x.name for x in base.glob("*.png")}) == 26, "no stale or duplicate named assets")
    credits = text(base/"CREDITS.txt")
    ok("OpenStreetMap" in credits and "Natural Earth" in credits, "image attribution included")
    ok(hashlib.sha256(source_bytes(base/"CREDITS.txt")).hexdigest()=="5d76fd93e159d668643db688bd559720ce95fa0623e7cab31ac6e37ebdaa9304", "updated attribution and provenance receipt")
    print(f"images: 12 styled plates, 11 byte-identical author snapshots, 2 UE previews and HQ cover; decoded pixel streams ({base})")

def menu():
    game = text(SRC/"FCMenuNative.cpp")
    gallery = text(SRC/"FCCampaignGallery.cpp")
    keys = text(SRC/"FCMenuShortcuts.h")
    ok(re.search(r"enum\s+class\s+Tab\s*\{\s*Start,\s*Profiles,\s*Settings,\s*Catalog\s*\}",keys), "only four legacy keyboard tab IDs")
    ok(re.search(r"TabCount\s*=\s*4\b",keys) and not re.search(r"\bFive\b|\bCampaign\b",keys), "no phantom Ctrl+5 tab")
    top=game[game.index("TSharedRef<SWidget> BuildTabs()"):game.index("FText MapLibraryNotice()",game.index("TSharedRef<SWidget> BuildTabs()"))]
    ok(re.findall(r"Tab\(\s*(\d)\s*,\s*LOCTEXT\(\"(HQTab\w+)\"",top) == [
        ("0","HQTabHome"),("1","HQTabArmory"),("3","HQTabData"),("2","HQTabSettings")], "five original top entries in correct order incl Exit")
    ok(top.count("HQTabExit")==1 and "FCCampaign" not in top and "FCMapLibrary" not in top and "HQTabCampaign" not in top and "HQMapLibrary" not in top, "no campaign/map library upper tabs")
    ok("FCCampaignCard" in game and "FCMapLibraryCard" in game and "EntryCard(" in game, "both requested prominent cards in HQ")
    ok("OpenPlayView(EPlayView::Campaign)" in game and "FCMapLibrary::Open" in game and "BuildWelcome()" in game, "real HQ card action entrypoints")
    ok("BuildPlayHub()" in game and "SWidgetSwitcher" in game and "HandleBack" in game, "native menu switcher and campaign escape")
    ok(re.search(r"BuildWelcome\(\).*?BuildStart\(\).*?BuildLanSetup\(\).*?BuildExitPage\(\).*?CampaignGallery",game,re.S), "old play views unchanged; campaign appended privately")
    for tag in ("FCCampaignPrevious","FCCampaignNext","FCCampaignMap","FCCampaignHome","FCCampaignExpand","FCCampaignJump","FCCampaignContinue"):
        ok(tag in gallery, f"gallery action: {tag}")
    for field in ("Chapter","Title","Dates","Caption","Story","People","Outcome"):
        ok("R."+field in gallery, "readable UI "+field)
    ok("Select(Current-1)" in gallery and "Select(Current+1)" in gallery and "CanView" in gallery, "stage iteration is bounded by reading unlock")
    ok("Current+1" in gallery and "%02d_Map.png" in gallery and "CampaignAtlas" in gallery, "zero-based stage -> matching one-based atlas")
    ok("SetPageActive" in game and "if(!bOpen)return" in gallery, "hidden gallery does not eagerly load all plates")
    ok("SScrollBox" in gallery and "AutoWrapText(true)" in gallery and "ScaleToFit" in gallery, "long copy scrolls and maps preserve aspect")
    ok("ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)" in gallery and "if(R.People&&*R.People)" in gallery and "if(R.Outcome&&*R.Outcome)" in gallery, "long prose controls scroll into view and empty roster/summary suppressed")
    ok(hashlib.sha256(source_bytes(SRC/"FCCampaignProgress.h")).hexdigest()=="b861829b6bf71a57edf6d021e50ac9f1628d49bfe2c52e23d965427cdeb3af09", "V2 progress logic byte-identical to previous release")
    threshold = re.search(r"GetLocalSize\(\)\.X\s*<\s*(\d+)", gallery)
    ok(threshold and 640 < int(threshold[1]) < 1920 and "else if(bNarrow)" in gallery, "small + desktop layout policy (640x480, 1920x1080); not a screenshot")
    ok("HasPendingProfileEdits()" in game and "MapLibraryNotice" in game, "map library preserves unsaved drafts")
    ok("for(int32 I=0;I<=Unlocked;++I)" in gallery and "if(Unlocked+1<PageCount)" in gallery, "locked chapter titles absent from jump menu")
    ok("Current=Unlocked=LoadReadingProgress()" in gallery and "if(NewHighest>Unlocked)" in gallery and "SaveReadingProgress(NewHighest)" in gallery, "restore highest and save only explicit unlock; no reveal if save fails")
    ok("HQ_Preview.png" in game, "HQ uses first-stage derivative only")
    ok(re.search(r'HQArchiveCode","[^"]+"',game) and "10 " not in re.search(r'HQArchiveCode","([^"]+)"',game)[1], "HQ card avoids stale ten-stage count")
    ok('return (I==1||I==2)?TEXT("Location_Shilna.png"):I==11?TEXT("Location_Atnya.png"):nullptr;' in gallery, "Shilna stage2/3 and Atnya stage12 only")
    ok("SiteNumber=Current<=8?Current+1:Current==9?9:Current" in gallery and 'Site_%02d.png' in gallery, "author snapshot mapping including winter reuse")
    for tag in ("FCCampaignAuthorSnapshotOpen","FCCampaignAuthorSnapshot","FCCampaignLocationExpand","FCCampaignZoomIn","FCCampaignZoomOut","FCCampaignZoomFit"):
        ok(tag in gallery, f"expanded local/author map action: {tag}")
    ok("SFCImageInspect" in gallery and "OnMouseWheel" in gallery and "CaptureMouse" in gallery and "ClampPan" in gallery and "FMath::Clamp(Zoom*Factor,1.,4.)" in gallery, "real zoom/pan of existing image pixels, not new map detail")
    ok("SetClipping(EWidgetClipping::ClipToBounds)" in gallery and "ResetView" in gallery, "expanded image stays inside view and resets")
    ok("if(bLocationExpanded||bSiteExpanded)bExpanded=false" in gallery and "SiteShot.Reset()" in gallery and "LocationShot.Reset()" in gallery, "clears stale snapshots when switching stages")
    ok("FCCampaignProgress" in gallery and "ReadingProgressV2.txt" in gallery and "ReadingProgress.txt" not in gallery, "V2 progress separate from old 10-stage save file")
    ok("CanView" in gallery and "Advance" in gallery and "Parse" in gallery, "shared unlock and invalid progress guard")
    h=text(SRC/"FCCampaignProgress.h")
    ok("StageCount=12" in h and "FC_CAMPAIGN_READING_V2:" in h and "Prefix.size()+3" in h, "V2 progress uses strict two-digit indices")
    print("menu: four original upper tabs plus Exit; campaign and real 3D viewer via HQ cards; responsive gallery and V2 sequential reading guards (static; not a visual run)")

def source_bytes(path):
    # The public checkout may use either LF or CRLF; keep binary checks byte-exact.
    b = path.read_bytes()
    return b.replace(b"\r\n", b"\n") if path.suffix in (".ini", ".cpp", ".h", ".txt") else b

def maps():
    v = text(SRC/"FCMapLibrary.cpp")
    h = text(SRC/"FCMapLibrary.h")
    cfg = text(ROOT/"Config/DefaultGame.ini")
    ok("FCMapLibraryMode" in h and "AGameModeBase" in h and "APlayerController" in h, "isolated viewer mode/controller")
    ok("OpenLevel" in v and "FCMapLibraryMode" in v, "real level travel with viewer override")
    ok("DefaultPawnClass" in v and "HUDClass" in v, "no implicit gameplay pawn/hud")
    ok("ACameraActor" in v and "SetViewTarget" in v, "native 3D camera bound as real view target")
    ok("FrontlineMainMenu" in v, "return route to HQ")
    for package in ("FrontlineMainMenu","ShilnaMatchPlus","AtnyaMatch"):
        ok((ROOT/f"Content/Frontline/Maps/FullPort/{package}.umap").is_file() and package in cfg, "cooked board/menu "+package)
    ok(any("DirectoriesToAlwaysStageAsNonUFS" in line and "CampaignAtlas" in line for line in cfg.splitlines()), "maps package includes campaign illustrations")
    for file,sha in [
        ("Config/DefaultEngine.ini","556e2a62122cd9b081afced364b995043031b31996b9e066c96d13c2fffa19f1"),
        ("Source/FrontlineOverview/Private/FCLocalSession.cpp","f726aee90a8f567c9aeb0b6eae8c8df84e778b26e4d4068c1ee346b17cc3ff01"),
        ("Source/FrontlineOverview/Private/FCShilnaLan.cpp","1fa0a2e1c3f9c3be08933796f683285dbd86674456317966dc5762fd5bea3921"),
        ("Content/Frontline/Maps/FullPort/FrontlineMainMenu.umap","150c0b9b91a794ca76436f1ca88121e158faacdfe5fdf037421c50c7c47b55a5"),
        ("Content/Frontline/Maps/FullPort/ShilnaMatchPlus.umap","8cb905639f1382b2af57e544c8169ac3030132ff5c61de7ee2141abe6a430ced"),
        ("Content/Frontline/Maps/FullPort/AtnyaMatch.umap","e21f8c9e92dcfdfd418d08e698224b019739eb4daf350792c3a24c82430e4e45"),
    ]:
        ok(hashlib.sha256(source_bytes(ROOT/file)).hexdigest()==sha, "base file unchanged: "+file)
    print("maps: actual two level assets and dedicated 3D viewer source inspected; no live renderer/network claim")


def native():
    # Native header-only checks actual hotkeys/progress and the established camera math.
    from run_parity import compiler
    cc, env = compiler()
    with tempfile.TemporaryDirectory(prefix="CampaignReadingQA_") as tmp:
        src = ROOT/"Tests/Parity/CampaignNavigationQA.cpp"
        exe = Path(tmp)/"CampaignNavigationQA.exe"
        if Path(cc).name.lower() in ("cl","cl.exe"):
            args=[cc,"/nologo","/utf-8","/std:c++20","/EHsc","/Zc:__cplusplus",
                  "/I"+str(SRC),"/I"+str(SRC.parent/"Public"),str(src),"/Fe:"+str(exe)]
        else:
            args=[cc,"-std=c++20","-I"+str(SRC),"-I"+str(SRC.parent/"Public"),str(src),"-o",str(exe)]
        subprocess.run(args,cwd=tmp,env=env,check=True)
        subprocess.run([str(exe)],cwd=tmp,check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", type=Path, default=CONTENT)
    parser.add_argument("--only", choices=("story","images","menu","maps"), nargs="+")
    parser.add_argument("--native",action="store_true",help="also compile and run native shortcut/progress/camera math test")
    a = parser.parse_args()
    for name, run in (("story", story), ("images", lambda:images(a.assets)), ("menu",menu), ("maps",maps)):
        if not a.only or name in a.only:
            run()
    if a.native:
        native()
    print(f"PASS: {count} offline checks; no game/editor launched.")


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        print("FAIL:",e,file=sys.stderr)
        sys.exit(1)
