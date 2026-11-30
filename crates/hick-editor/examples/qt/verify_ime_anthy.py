"""Relocate packaged Anthy without changing its conversion code or desktop state."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import xml.etree.ElementTree as ET


def prepare(args):
    sdk = args.anthy
    data = sdk / "usr/share/ibus-anthy"
    library = sdk / "usr/lib/x86_64-linux-gnu"
    schemas = args.output / "anthy-schemas"
    schemas.mkdir()
    for source in (sdk / "usr/share/glib-2.0/schemas").glob("*.xml"):
        shutil.copyfile(source, schemas / source.name)
    subprocess.run(["glib-compile-schemas", str(schemas)], check=True)
    private_user = args.output / "anthy-user"
    private_user.mkdir()
    project = Path(__file__).resolve().parents[4]
    launcher = args.output / "anthy-launch.py"
    launcher.write_text("\n".join([
        "import ctypes, os, runpy, sys",
        f"sys.path.insert(0, {str(data / 'engine')!r})",
        "import _config",
        f"_config.PKGDATADIR = {str(data)!r}",
        f"_config.LIBEXECDIR = {str(sdk / 'usr/libexec')!r}",
        f"os.environ['GSETTINGS_SCHEMA_DIR'] = {str(schemas)!r}",
        "os.environ['GSETTINGS_BACKEND'] = 'memory'",
        "from gi.repository import Gio, GLib",
        "common = Gio.Settings.new('org.freedesktop.ibus.engine.anthy.common')",
        "assert common.set_int('input-mode', 0)",
        "dictionaries = Gio.Settings.new('org.freedesktop.ibus.engine.anthy.dict')",
        f"prefix = {str(data)!r}",
        "files = {name: GLib.Variant('as', [item.replace('/usr/share/ibus-anthy', prefix) for item in paths]) for name, paths in dictionaries.get_value('files').unpack().items()}",
        "assert dictionaries.set_value('files', GLib.Variant('a{sv}', files))",
        f"library = ctypes.CDLL({str(library / 'libanthy.so.1')!r}, mode=ctypes.RTLD_GLOBAL)",
        "library.anthy_conf_override.argtypes = [ctypes.c_char_p, ctypes.c_char_p]",
        "library.anthy_conf_override.restype = None",
        f"library.anthy_conf_override(b'CONFFILE', {str(sdk / 'etc/anthy/anthy-conf').encode()!r})",
        f"library.anthy_conf_override(b'prefix', {str(sdk / 'usr').encode()!r})",
        f"library.anthy_conf_override(b'ANTHYDIR', {str(sdk / 'usr/share/anthy').encode()!r})",
        f"library.anthy_conf_override(b'DIC_FILE', {str(sdk / 'usr/share/anthy/anthy.dic').encode()!r})",
        f"runpy.run_path({str(data / 'engine/main.py')!r}, run_name='__main__')", ""]))
    # Legacy Anthy uses ~/.anthy. Keep HOME unchanged and mount a private user
    # directory only inside the owned engine's mount namespace. Re-expose source
    # read-only and this receipt directory writable after that private mount.
    command = ["bwrap", "--ro-bind", "/", "/", "--bind", str(private_user), str(Path.home()),
        "--ro-bind", str(project), str(project), "--bind", str(args.output), str(args.output),
        "--proc", "/proc", "--dev", "/dev", "--unshare-pid", "--die-with-parent",
        "--chdir", "/", "/usr/bin/python3", str(launcher), "--ibus"]
    executor = args.output / "anthy-exec.py"
    executor.write_text("import subprocess, sys\n"
        + f"with open({str(args.output / 'anthy-engine.log')!r}, 'ab') as log:\n"
        + f"    sys.exit(subprocess.call({command!r}, stdout=log, stderr=subprocess.STDOUT))\n")
    component = ET.parse(sdk / "usr/share/ibus/component/anthy.xml")
    root = component.getroot()
    root.find("exec").text = shlex.join(["/usr/bin/python3", str(executor)])
    root.remove(root.find("engines"))
    root.append(ET.parse(data / "engine/default.xml").getroot())
    component.write(args.output / "components/anthy.xml", encoding="utf-8", xml_declaration=True)
    os.environ["LD_LIBRARY_PATH"] = os.pathsep.join(filter(None, [str(library), os.environ.get("LD_LIBRARY_PATH", "")]))
    os.environ["GI_TYPELIB_PATH"] = os.pathsep.join(filter(None, [str(library / "girepository-1.0"), os.environ.get("GI_TYPELIB_PATH", "")]))
    return ["/usr/bin/python3", str(executor)]

