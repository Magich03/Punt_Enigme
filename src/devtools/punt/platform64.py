"""Emit a sibling x64 project using the same PUNT file list as the VPC Win32 project."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET

def native64(path, src):
    project = path.with_suffix('.x64.vcxproj')
    text = path.read_text(encoding='utf-8-sig')
    text = text.replace('|Win32','|x64').replace('>Win32<','>x64<').replace('MachineX86','MachineX64')
    text = text.replace('COMPILER_MSVC32','COMPILER_MSVC64;WIN64;_WIN64;PLATFORM_64BITS')
    text = text.replace('_USE_32BIT_TIME_T;', '').replace('/SAFESEH','').replace('/MACHINE:X86','/MACHINE:X64')
    text = text.replace('\\build\\','\\build\\x64\\').replace('/build/','/build/x64/')
    text = re.sub(r'(?i)dx9sdk\\lib\b',r'thirdparty\\dxsdk\\lib\\x64',text)
    text = text.replace('thirdparty\\dxsdk\\lib\\x64\\ddraw.lib','lib\\common\\x64\\dx11sdk\\ddraw.lib')
    text = re.sub(r'(?im)^\s*<Library Include="[^"]*\\(?:nvapi|ATI_Compress_MT_VC8|binkw32|mss32)\.lib" />','',text)
    text = text.replace('public\\steam_api.lib','public\\win64\\steam_api64.lib')
    text = re.sub(r'(?im)^\s*<Library Include="DESKey\\[^"]+" />','',text)
    text = re.sub(r'<EnableEnhancedInstructionSet>.*?</EnableEnhancedInstructionSet>', '', text)
    text = re.sub(r'<ImageHasSafeExceptionHandlers>.*?</ImageHasSafeExceptionHandlers>', '', text)
    text = re.sub(r'<BaseAddress>.*?</BaseAddress>', '', text)
    text = re.sub(r'(<ProjectReference Include="(?![^"]*\\build\\)[^"]+)\.vcxproj"',r'\1.x64.vcxproj"',text)
    if path.stem == 'hammer_dll':
        text = text.replace('Hammer___Win32_', 'Hammer___x64_')
    if path.stem == 'launcher_main':
        text = text.replace('<TargetName>punt</TargetName>', '<TargetName>punt_win64</TargetName>')
        text = text.replace(r'$(OutDir)\punt.exe', r'$(OutDir)\$(TargetName).exe')
        if '<TargetName>punt_win64</TargetName>' not in text or r'$(OutDir)\punt.exe' in text:
            raise RuntimeError('Invalid Win64 launcher output')
    text = text.replace(str(src.parent/'game/bin')+'"',str(src.parent/'game/bin/x64')+'"')
    text = text.replace(str(src.parent/'game/punt/bin')+'"',str(src.parent/'game/punt/bin/x64')+'"')
    text = re.sub(r'(?im)^\s*<Library Include="[^"]*\\libcef(?:_dll_wrapper)?\.lib">[^<]*<ExcludedFromBuild [^>]+>true</ExcludedFromBuild>\s*</Library>', '', text)
    text = text.replace(str(src.parent/'game/bin/tools')+'"',str(src.parent/'game/bin/x64/tools')+'"')
    if path.stem == 'valve_avi':
        # The supplied Bink SDK has only a Win32 import library.
        text = re.sub(r'(?im)^\s*<ClCompile Include="bink\.cpp" />','',text)
    if path.stem == 'vstdlib':
        props = '<Import Project="$(VCTargetsPath)\\Microsoft.Cpp.props" />'
        text = text.replace(props,props+'\n  <Import Project="$(VCTargetsPath)\\BuildCustomizations\\masm.props" />')
        text = text.rsplit('</Project>',1)[0]+"""  <ItemGroup>
    <MASM Include="getstackptr64.asm" />
  </ItemGroup>
  <Import Project="$(VCTargetsPath)\\BuildCustomizations\\masm.targets" />
</Project>
"""
        if 'masm.props' not in text:
            raise RuntimeError('Missing Visual C++ property import')
    ET.fromstring(text)
    if not project.exists() or project.read_text(encoding='utf-8') != text:
        project.write_text(text,encoding='utf-8')
    filters = Path(str(path)+'.filters')
    if filters.exists():
        target = Path(str(project)+'.filters')
        if not target.exists() or target.read_bytes() != filters.read_bytes():
            target.write_bytes(filters.read_bytes())
    return project
