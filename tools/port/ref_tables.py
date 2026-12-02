"""tools/port/ref_tables.py — reading the open-space reference's own data files (their XML text form) for the port scripts:
a global's named values, a table's row by its id, a row's lists. The files' folder is never written into the repo: pass it
on the command line or in DQ_REF_ASSETS (the folder that holds the reference's global files and its metadata/ tree)."""
import os, pathlib, re, sys


def assets_dir(argv, i=1):
    """the reference's assets folder: argv[i] if it's a folder holding the globals, else DQ_REF_ASSETS"""
    if len(argv) > i and (pathlib.Path(argv[i]) / 'gcspaceshipglobals.global.MXML').exists():
        return pathlib.Path(argv[i]), i + 1
    env = os.environ.get('DQ_REF_ASSETS')
    if env and (pathlib.Path(env) / 'gcspaceshipglobals.global.MXML').exists():
        return pathlib.Path(env), i
    sys.exit('the reference assets folder: pass it first, or set DQ_REF_ASSETS')


def find(folder, pattern):
    """the one file in folder matching pattern (the tables' names carry a prefix we don't write down)"""
    m = sorted(pathlib.Path(folder).glob(pattern))
    if not m: sys.exit('no %s in %s' % (pattern, folder))
    return m[0]


_cache = {}
def text(path):
    p = str(path)
    if p not in _cache: _cache[p] = pathlib.Path(p).read_text(errors='ignore')
    return _cache[p]


def _conv(v):
    if v in ('true', 'false'): return v == 'true'
    try:
        f = float(v)
        return int(f) if re.fullmatch(r'-?\d+', v) else f
    except ValueError:
        return v


def scalar(t, name, within=None):
    """the first <Property name="name" value="v" /> (inside the struct named `within` when given)"""
    if within:
        t = struct(t, within)
    m = re.search(r'<Property name="%s" value="([^"]*)" />' % re.escape(name), t)
    if not m: raise KeyError(name)
    return _conv(m.group(1))


def struct(t, name_or_id):
    """the text of a struct: <Property name="X" value="Type"> ... its matching </Property>, or a row by its _id"""
    m = re.search(r'<Property name="%s"(?: value="[^"]*")?>' % re.escape(name_or_id), t) or \
        re.search(r'<Property name="[^"]*" value="[^"]*" _id="%s">' % re.escape(name_or_id), t)
    if not m: raise KeyError(name_or_id)
    depth, i = 1, m.end()
    for mm in re.finditer(r'<Property [^>]*?(/?)>|</Property>', t[i:]):
        if mm.group(0).startswith('</'): depth -= 1
        elif mm.group(1) != '/': depth += 1
        if depth == 0: return t[m.start():i + mm.end()]
    return t[m.start():]


def values(t, name):
    """every value of a property named `name` in this text, in order"""
    return [_conv(v) for v in re.findall(r'<Property name="%s" value="([^"]*)" />' % re.escape(name), t)]
