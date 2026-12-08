"""Exercise Rosetta dyld injection and FEX-style late loading on both slices."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

library_source = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="discord-bootstrap-") as tmp:
    root = Path(tmp).resolve()
    plugin = root / "plugin with spaces"
    plugin.mkdir()
    library = plugin / "discord-rpc.dylib"
    shutil.copyfile(library_source, library)
    output = root / "result"
    host = plugin / "host"
    host.write_text(f'''#!{sys.executable}
import os, sys
from pathlib import Path
assert int(sys.argv[1]) == os.getppid()
for name in os.environ:
    assert not name.startswith(("DYLD_", "STEAM_DYLD_", "NOTPROTON_PLUGIN_", "NOTPROTON_OVERLAY_")), name
assert "DISCORD_RPC_PLUGIN" not in os.environ
assert "NOTPROTON_GAME_LOADER" not in os.environ
assert "WINELOADER" not in os.environ
assert "WINEDLLPATH" not in os.environ
assert os.environ["WINEPREFIX"] == os.environ["EXPECTED_PREFIX"]
assert os.environ["WINESERVER"] == os.environ["EXPECTED_SERVER"]
with Path(os.environ["RESULT"]).open("a") as f:
    f.write("\\n".join(sys.argv[2:]) + "\\n")
''')
    host.chmod(0o755)
    (plugin / "notproton-discord.exe").touch()
    source = root / "fixture.c"
    source.write_text('''#include <dlfcn.h>
#include <stdlib.h>
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc > 1) {
        void *h = dlopen(argv[1], RTLD_NOW);
        if (!h || !dlopen(argv[1], RTLD_NOW)) return 2;
        if (getenv("DISCORD_RPC_PLUGIN")) return 3;
    }
    sleep(1);
    return 0;
}
''')
    prefix = root / "prefix with spaces"
    prefix.mkdir()
    runner = root / "runner with spaces"
    for arch, suffix in (("arm64", "aarch64-unix/wine.app/Contents/MacOS/wine"),
                         ("x86_64", "x86_64-unix/wine")):
        loader = runner / "lib/wine" / suffix
        loader.parent.mkdir(parents=True)
        subprocess.run(["cc", "-arch", arch, str(source), "-o", str(loader)], check=True)
        for mode in ("dyld", "dlopen"):
            env = dict(os.environ, CX_ROOT=str(runner), WINEPREFIX=str(prefix),
                       RESULT=str(output), EXPECTED_PREFIX=str(prefix),
                       EXPECTED_SERVER=str(runner / "bin/wineserver"),
                       WINESERVER=str(runner / "bin/wineserver"),
                       WINELOADER="/wrong/loader", WINEDLLPATH="/game/dlls",
                       NOTPROTON_PLUGIN_LIBS=str(library), NOTPROTON_PLUGIN_PATCHES="game patches",
                       NOTPROTON_PLUGIN_DLLS="game DLLs", STEAM_DYLD_INSERT_LIBRARIES="/overlay.dylib",
                       NOTPROTON_OVERLAY_SHIM="/shim.dylib", NOTPROTON_GAME_LOADER="1")
            if mode == "dyld":
                env["DYLD_INSERT_LIBRARIES"] = str(library)
            command = [loader] + ([str(library)] if mode == "dlopen" else [])
            # No opt-in must never start a relay, even when loaded.
            subprocess.run(command, env=env, check=True)
            assert not output.exists()
            env["DISCORD_RPC_PLUGIN"] = "1"
            subprocess.run(command, env=env, check=True)
            assert output.read_text().splitlines() == [str(loader), str(plugin / "notproton-discord.exe")]
            output.unlink()
            print(f"  ok    {arch} {mode}: one relay, original loader, clean environment")
