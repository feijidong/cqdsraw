"""Build x64 Windows on Windows, Linux, or macOS with LLVM-MinGW and Ninja."""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys, tarfile, zipfile, re

root = Path(__file__).resolve().parent
os.chdir(root)
vendor = root.parent / 'third_party'
build = root / 'build'
dist = root / 'dist'
for d in (build, dist):
    d.mkdir(exist_ok=True)
prefix = 'x86_64-w64-mingw32-'
flags = ['-G','Ninja','-DCMAKE_SYSTEM_NAME=Windows','-DCMAKE_SYSTEM_PROCESSOR=x86_64',
         '-DCMAKE_BUILD_TYPE=Release','-DCMAKE_C_COMPILER='+prefix+'clang',
         '-DCMAKE_CXX_COMPILER='+prefix+'clang++','-DCMAKE_RC_COMPILER='+prefix+'windres']
def run(*args):
    subprocess.run(args, check=True)

for line in (vendor/'SHA256SUMS').read_text().splitlines():
    checksum, name = line.split()
    archive = vendor / name
    if hashlib.sha256(archive.read_bytes()).hexdigest() != checksum:
        sys.exit('Wrong archive checksum: '+name)
    stamp = build / (name+'.sha256')
    if not stamp.exists() or stamp.read_text() != checksum:
        with tarfile.open(archive) as tf:
            tf.extractall(build,filter='data')
        stamp.write_text(checksum)

run('cmake','-S','build/libjpeg-turbo-3.1.3','-B','build/jpeg', *flags,
    '-DCMAKE_INSTALL_PREFIX='+str(build/'stage'),'-DENABLE_SHARED=OFF','-DWITH_SIMD=OFF','-DWITH_TURBOJPEG=OFF')
run('cmake','--build','build/jpeg','--target','jpeg-static','-j','8')
run('cmake','-S','.','-B','build/main',*flags)
run('cmake','--build','build/main','--target','codec' if '--deps' in sys.argv else 'cqdsraw','-j','8')
if '--deps' in sys.argv:
    sys.exit(0)
package = dist / 'cqdsraw'
licenses = package/'Licenses'
licenses.mkdir(parents=True,exist_ok=True)
exe = package/'cqdsraw.exe'
shutil.copyfile(build/'main/cqdsraw.exe',exe)
imports = subprocess.check_output([prefix+'objdump','-p',exe],text=True)
dlls = re.findall('DLL Name: (.+)',imports)
print('Imports:',dlls)
for dll in dlls:
    if dll.lower().startswith('api-ms-win-'): continue
    if dll.lower() not in {n+'.dll' for n in
        'kernel32 msvcrt ucrtbase user32 ole32 oleaut32 gdi32 gdiplus shell32 comctl32 comdlg32 shlwapi ws2_32 uuid advapi32 dwmapi bcrypt ntdll'.split()}:
        sys.exit('Unexpected DLL: '+dll)
for path in ('LibRaw-0.22.3/LICENSE.CDDL','LibRaw-0.22.3/COPYRIGHT','libjpeg-turbo-3.1.3/README.ijg','libjpeg-turbo-3.1.3/LICENSE.md','zlib-1.3.2/LICENSE'):
    shutil.copy(build/path,licenses)
shutil.copy(vendor/'LibRaw-0.22.3.tar.gz', licenses)
shutil.copy(vendor/'NOTICE.txt',licenses)
shutil.copy(vendor/'LLVM-MinGW.txt',licenses)
shutil.copy('Usage.txt',package)
with zipfile.ZipFile(dist/'cqdsraw-1.0.0-windows-x64-portable.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
    for path in sorted(package.rglob('*')):
        if path.is_file(): z.write(path, path.relative_to(dist))
run('makensis','-V2','setup.nsi')
