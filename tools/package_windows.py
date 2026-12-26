"""Package a Windows Release build. Run from the repository root."""
from pathlib import Path
import sys
from zipfile import ZipFile, ZIP_DEFLATED

build = Path(sys.argv[1])
output = Path(sys.argv[2])
with ZipFile(output, 'w', ZIP_DEFLATED) as archive:
    archive.write(build / 'LightPathReboot.exe', 'LightPathReboot.exe')
    for name in ['Start-Prism.cmd', 'Start-Core.cmd', 'Start-Experiment.cmd']:
        archive.write(name)
    for file in sorted(Path('assets').rglob('*')):
        if file.is_file() and file.suffix.lower() in {'.jpg', '.png', '.md'}:
            archive.write(file)
    archive.write('vendor/glfw/LICENSE.md', 'glfw-license.md')
    archive.write('vendor/glm/copying.txt', 'glm-license.txt')
    stb = Path('vendor/stb_image.h').read_text(encoding='utf8')
    license_text = stb.split('ALTERNATIVE A - MIT License')[-1].split('----')[0]
    assert 'Sean Barrett' in license_text
    archive.writestr('stb-license.txt', license_text)
    archive.write('docs/windows.txt', 'README.txt')
with ZipFile(output) as archive:
    assert archive.testzip() is None
print(output, output.stat().st_size)
