"""Extract Windows SDK MSIs without registering/installing them on the machine."""
import ctypes
import pathlib
import subprocess
import shutil

msi = ctypes.WinDLL('msi')
uint = ctypes.c_uint
msi.MsiOpenDatabaseW.argtypes = [ctypes.c_wchar_p, ctypes.c_void_p, ctypes.POINTER(uint)]
msi.MsiDatabaseOpenViewW.argtypes = [uint, ctypes.c_wchar_p, ctypes.POINTER(uint)]
msi.MsiRecordGetStringW.argtypes = [uint, uint, ctypes.c_wchar_p, ctypes.POINTER(uint)]

def rows(db, query, columns):
    view = uint()
    assert msi.MsiDatabaseOpenViewW(db, query, ctypes.byref(view)) == 0, query
    assert msi.MsiViewExecute(view, 0) == 0
    result = []
    while True:
        record = uint()
        code = msi.MsiViewFetch(view, ctypes.byref(record))
        if code == 259:
            break
        assert code == 0, code
        fields = []
        for i in range(1, columns + 1):
            size = uint(32767)
            buf = ctypes.create_unicode_buffer(size.value + 1)
            assert msi.MsiRecordGetStringW(record, i, buf, ctypes.byref(size)) == 0
            fields.append(buf.value)
        result.append(fields)
        msi.MsiCloseHandle(record)
    msi.MsiCloseHandle(view)
    return result

def extract(src, dest):
    src, dest = pathlib.Path(src).resolve(), pathlib.Path(dest).resolve()
    db = uint()
    assert msi.MsiOpenDatabaseW(str(src), None, ctypes.byref(db)) == 0, str(src)
    try:
        directories = {k: (p, n) for k,p,n in rows(db, 'SELECT `Directory`, `Directory_Parent`, `DefaultDir` FROM `Directory`', 3)}
        components = dict(rows(db, 'SELECT `Component`, `Directory_` FROM `Component`', 2))
        files = rows(db, 'SELECT `File`, `Component_`, `FileName`, `Sequence` FROM `File`', 4)
        cabinets = rows(db, 'SELECT `Cabinet`, `LastSequence` FROM `Media`', 2)
    finally:
        msi.MsiCloseHandle(db)
    def directory(key):
        if not key or key == 'TARGETDIR':
            return dest
        parent, name = directories[key]
        name = name.split(':')[0].split('|')[-1]
        if key in ('ProgramFilesFolder', 'ProgramFiles64Folder'):
            name = '.'
        return directory(parent) / name
    temp = dest / '_cab_extract'
    temp.mkdir(parents=True, exist_ok=True)
    previous = 0
    for cabinet, last in sorted(cabinets, key=lambda r: int(r[1])):
        last = int(last)
        if not cabinet:
            previous = last
            continue
        assert not cabinet.startswith('#'), 'Embedded CAB is not expected for SDK'
        subprocess.run(['expand.exe', '-F:*', str(src.parent / cabinet), str(temp)], check=True, stdout=subprocess.DEVNULL)
        for file_id, component, name, sequence in files:
            if previous < int(sequence) <= last:
                if file_id.startswith('cat') and not (temp / file_id).exists():
                    continue  # Installation catalog; not a compiler input.
                out = directory(components[component]) / name.split('|')[-1]
                out.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(temp / file_id, out)
        previous = last

if __name__ == '__main__':
    import sys
    extract(sys.argv[1], sys.argv[2])
