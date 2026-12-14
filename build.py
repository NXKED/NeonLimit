"""Baut dist/NeonUsage.exe. Braucht nur llvm-mingw (clang für Windows)."""
import glob, os, shutil, subprocess, sys, tempfile
sys.dont_write_bytecode = True
os.chdir(os.path.dirname(os.path.abspath(__file__)))
import settings

src = "".join(open(f, encoding="utf8").read() + "\n" for f in sorted(glob.glob("src/*.cpp")))
mark = "//@@SETTINGS_CPP@@"
assert src.count(mark) == 1
src = src.replace(mark, settings.cpp())
if os.environ.get("NEON_TEST"): src = src.replace("TaskbarNeonUsage", "TaskbarNeonUsTst")  # neben einer laufenden Fassung testen

cxx = os.environ.get("CXX") or shutil.which("x86_64-w64-mingw32-clang++") or next(iter(glob.glob(r"C:\Program Files\Windhawk\Compiler\bin\clang++.exe")), None)
if not cxx: sys.exit("No compiler found. Install llvm-mingw:  winget install MartinStorsjo.LLVM-MinGW.UCRT")
os.makedirs("dist", exist_ok=True)
exe = sys.argv[1] if len(sys.argv) > 1 else "dist/NeonUsage.exe"  # anderer Name, falls das Programm gerade läuft
with tempfile.TemporaryDirectory() as tmp:
    cpp = os.path.join(tmp, "NeonUsage.cpp")
    with open(cpp, "w", encoding="utf8") as f: f.write(src)
    r = subprocess.run([cxx, "-x", "c++", "-std=c++23", "-target", "x86_64-w64-mingw32", "-DUNICODE", "-D_UNICODE", "-DWINVER=0x0A00",
                        "-D_WIN32_WINNT=0x0A00", "-D_WIN32_IE=0x0A00", "-DNTDDI_VERSION=0x0A000008", "-D__USE_MINGW_ANSI_STDIO=0", "-O2", "-Wall", cpp,
                        "-static", "-municode", "-mwindows", "-s", "-o", exe,
                        "-lole32", "-loleaut32", "-luuid", "-lgdi32", "-lgdiplus", "-lshell32", "-luser32", "-lshlwapi", "-lcomdlg32"],
                       capture_output=True, text=True, encoding="utf8", errors="replace")
print((r.stdout + r.stderr)[:5000])
print("FAILED" if r.returncode else f"OK: {exe}, {os.path.getsize(exe) // 1024} KB")
sys.exit(r.returncode)
