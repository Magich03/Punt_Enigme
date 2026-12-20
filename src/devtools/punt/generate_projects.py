"""Generate PUNT projects for modern Visual Studio."""
import argparse
from cmake_visual_studio import CMAKE, configure
from platform64 import native64
import os
from pathlib import Path
import re
import subprocess
import shutil
import sys
import xml.etree.ElementTree as ET

TOOLS=Path(__file__).resolve().parent
ROOT=TOOLS.parents[1]
assert (ROOT/'game/client/client_punt.vpc').exists()
SRC=ROOT
PROJECTS=['fow','vtex','vtf2tga','vbspinfo','matchmakingbase','raytrace','matchmaking','stdshader_dx9','stdshader_dbg','datacache','soundemittersystem','scenefilecache','vscript','bonesetup','choreoobjects','gcsdk','particles','responserules_runtime','blobulator','meshutils','vgui_dll','vguimatsurface','vgui_surfacelib','shaderapidx9','inputsystem','studiorender','materialsystem','shaderlib','vpklib','launcher','launcher_main','filesystem_stdio','tier0','vstdlib','engine','bzip2','appframework','bitmap','dmxloader','interfaces','jpeglib','mathlib','matsys_controls','tier1','tier2','tier3','vgui_controls','videocfg','vtf',
          # SDK tools: map compilers (vbsp/vvis/vrad + VMPI), bsppack, shader compiler.
          'fgdlib','vmpi','lzma','vbsp','vvis_dll','vvis_launcher','vrad_dll','vrad_launcher','bsppack','shadercompile_dll','shadercompile_launcher',
          # Voice chat codec (Speex; libspeex.lib is in the tree). vaudio_miles needs the proprietary Miles SDK.
          'vaudio_speex','valve_avi',
          # Null shader API: vbsp/vvis/vrad (and the SDK tools) start materialsystem with it.
          'shaderapiempty',
          # Modules retail ships whose source is in this tree.
          'serverbrowser','soundsystem',
          # PUNT as its own game (game/punt/bin): Portal 2 game sources + PUNT folders, see server_punt.vpc.
          'server_punt','client_punt','modelbrowser','datamodel','movieobjects','dme_controls','nvtristriplib', 'mxtoolkitwin32', 'dmeutils', 'resourcefile', 'mdlobjects', 'mdllib', 'studiomdl', 'mdlcompile', 'QCGenerator', 'studiomdlgui', 'vtex_gui3', 'hlmv', 'hlfaceposer',
          'toolutils','dmserializers','pet','commedit','dmxconvert']
# Hammer is an MFC application; it is added only when the MSVC v143 MFC component is installed.
HAMMER=['hammer_dll','hammer_launcher']
NS='http://schemas.microsoft.com/developer/msbuild/2003'
ET.register_namespace('',NS)
CMAKE_DEFAULTS='-DCMAKE_PROJECT_INCLUDE='+(ROOT/'cmake/valve_debug_defaults.cmake').as_posix()
GAME=ROOT.parent/'game'
PUBLISH=f'"{sys.executable}" "{TOOLS/"publish.py"}" "$(TargetPath)" '
# Valve's slow-time prototype switch (cut content, always on). The rest of the cut content
# (reflection/stick gel, Schrodinger cube, paint gun) is plain code without any switch.
CUT_DEFINES={'slowtime':['USE_SLOWTIME=1']}
# Debugging like p2go: launcher_main starts the built game\punt.exe.
DEBUG_ARGS='-game punt -box3d -insecure -novid -windowed -w 1280 -h 720 -dev -condebug -nosteamcloud +developer 1'
def find_mfc():
    roots=[Path(os.environ.get(v,'')) / 'Microsoft Visual Studio' for v in ('ProgramFiles','ProgramFiles(x86)')]
    for root in roots:
        if root.is_dir():
            for header in root.glob('*/*/VC/Tools/MSVC/*/atlmfc/include/afx.h'): return header
    return None

def tag(name): return '{'+NS+'}'+name

def write_project(tree, path):
    ET.indent(tree,space='  ')
    data=ET.tostring(tree.getroot(),encoding='utf-8',xml_declaration=True)
    if not path.is_file() or path.read_bytes()!=data:
        path.write_bytes(data)

def set_value(parent,name,value):
    node=parent.find(tag(name))
    if node is None: node=ET.SubElement(parent,tag(name))
    node.text=value

def publish_events(path, root):
    """Turn Valve's "Publishing to ..\\game" post-build events into tools/publish.py calls.

    Valve's own command checks files out of Perforce first, so it cannot run here; the
    destination (taken from the event's Message) is kept, exactly like a Valve/p2go build.
    """
    publishing=False
    for event in root.findall('.//'+tag('PostBuildEvent')):
        message=event.find(tag('Message'))
        if message is None or not (message.text or '').startswith('Publishing to '):
            continue
        destination=(path.parent/message.text[len('Publishing to '):].strip()).resolve()
        # The game (and the DLC beta) load matchmaking.dll from bin\, not portal2\bin\.
        if path.stem=='matchmaking_portal2': destination=(GAME/'bin').resolve()
        if not destination.is_relative_to(GAME.resolve()):
            continue
        set_value(event,'Command',PUBLISH+f'"{destination}"')
        publishing=True
    if publishing:
        for node in root.iter(tag('PostBuildEventUseInBuild')): node.text='true'

def game_defines(path, root, defines):
    # PORTAL2_CUT_CONTENT was the old switch; the cut content is now plain code, so drop it if present.
    managed={d for values in CUT_DEFINES.values() for d in values}|{'PORTAL2_CUT_CONTENT'}
    for compile in root.iter(tag('ClCompile')):
        node=compile.find(tag('PreprocessorDefinitions'))
        if node is None or not node.text: continue
        values=[v for v in node.text.split(';') if v and v not in managed]
        node.text=';'.join(values[:-1]+defines+values[-1:] if values and values[-1].startswith('%(') else values+defines)

def write_debugger_settings():
    """launcher_main.vcxproj.user: F5 launches game\\punt.exe (see p2go README, "Debugging the engine")."""
    groups=''.join(f'''  <PropertyGroup Condition="'$(Configuration)|$(Platform)'=='{cfg}|Win32'">
    <LocalDebuggerCommand>{GAME/'punt.exe'}</LocalDebuggerCommand>
    <LocalDebuggerCommandArguments>{DEBUG_ARGS}</LocalDebuggerCommandArguments>
    <LocalDebuggerWorkingDirectory>{GAME}</LocalDebuggerWorkingDirectory>
    <LocalDebuggerEnvironment>SteamAppId=507500
SteamGameId=507500</LocalDebuggerEnvironment>
    <DebuggerFlavor>WindowsLocalDebugger</DebuggerFlavor>
  </PropertyGroup>
''' for cfg in ('Debug','Release'))
    user=SRC/'launcher_main/launcher_main.vcxproj.user'
    user.write_text(f'<?xml version="1.0" encoding="utf-8"?>\n<Project ToolsVersion="Current" xmlns="{NS}">\n{groups}</Project>\n',encoding='utf-8')

def modernize(path, defines=()):
    tree=ET.parse(path);root=tree.getroot();root.set('ToolsVersion','Current')
    static=any(n.text=='StaticLibrary' for n in root.findall('.//'+tag('ConfigurationType')))
    for group in root.findall(tag('PropertyGroup')):
        if group.get('Label')=='Globals': set_value(group,'WindowsTargetPlatformVersion','10.0')
        if group.get('Label')=='Configuration': set_value(group,'PlatformToolset','v143')
    for node in root.iter():
        name=node.tag.split('}')[-1]
        if name in ('PreBuildEventUseInBuild','PreLinkEventUseInBuild','PostBuildEventUseInBuild'): node.text='false'
        if name=='OutDir':
            # PUNT's server.dll/client.dll must not overwrite Portal 2's in build/bin
            sub='build/bin/punt' if '_punt' in path.stem else 'build/bin/paint' if '_paint' in path.stem else 'build/bin/aparature' if '_aparature' in path.stem else 'build/bin'
            node.text=str(ROOT/('build/lib' if static else sub))+'\\$(Configuration)\\'
        if name=='IntDir': node.text=str(ROOT/'build/obj'/path.stem)+'\\$(Configuration)\\'
        if name=='Command' and node.text and 'texttoarray.pl' in node.text:
            destination=node.text.split('>',1)[1].strip().strip('"')
            node.text=f'"{sys.executable}" "{TOOLS / "text_to_array.py"}" "%(FullPath)" "g_Script_%(Filename)" "{destination}"'
        if name=='Command' and node.text:
            node.text=re.sub(r'(?m)^([^\s"]*protoc\.exe)(?=\s)',
                lambda match: f'"{sys.executable}" "{TOOLS / "protoc_incremental.py"}" "{SRC / "devtools/bin/protoc.exe"}"', node.text)
        if name=='AdditionalOptions' and node.text: node.text=node.text.replace('/d2Zi+','').replace('/MP2','/MP').replace('/MP','/MP2')
        # /Gm is deprecated in v143 and conflicts with /MP; /ZI (Edit and Continue) conflicts with /SAFESEH.
        if name=='MinimalRebuild': node.text='false'
        if name=='DebugInformationFormat' and node.text=='EditAndContinue': node.text='ProgramDatabase'
    for group in root.findall(tag('ItemGroup')):
        for item in list(group):
            if item.tag==tag('CustomBuild') and any('-crc2' in (x.text or '') for x in item.findall(tag('Command'))):
                group.remove(item)
    for link in root.findall('.//'+tag('Link')):
        set_value(link,'ProgramDatabaseFile','$(OutDir)$(TargetName).pdb')
        set_value(link,'ImportLibrary','$(OutDir)$(TargetName).lib')
        if path.stem == 'shaderapidx9':
            deps=link.find(tag('AdditionalDependencies'))
            value=deps.text if deps is not None and deps.text else '%(AdditionalDependencies)'
            if 'legacy_stdio_definitions.lib' not in value:
                set_value(link,'AdditionalDependencies',value+';legacy_stdio_definitions.lib')
    for lib in root.findall('.//'+tag('Lib')):
        set_value(lib,'OutputFile',str(ROOT/'build/lib')+'\\$(Configuration)\\'+path.stem+'.lib')
    publish_events(path,root)
    game_defines(path,root,list(defines))
    write_project(tree,path)

def connect_dependencies(projects, update_paths=None):
    libraries={}
    for name,rel,guid in projects:
        path=SRC/rel.replace('\\','/');tree=ET.parse(path)
        if any(n.text in ('StaticLibrary','DynamicLibrary') for n in tree.findall('.//'+tag('ConfigurationType'))):
            libraries[path.stem.lower()]=(path,guid)
            for target in tree.findall('.//'+tag('TargetName')):
                if target.text: libraries[target.text.lower()]=(path,guid)
    for name,rel,guid in projects:
        path=SRC/rel.replace('\\','/');tree=ET.parse(path);root=tree.getroot();refs=[]
        if update_paths is not None and path.resolve() not in update_paths: continue
        if path.resolve().is_relative_to(SRC/'build'): continue
        for group in root.findall(tag('ItemGroup')):
            for item in list(group):
                if item.tag!=tag('Library'):continue
                key=Path(item.get('Include','').replace('\\','/')).stem.lower()
                if key in libraries:
                    group.remove(item);refs.append(libraries[key])
        for node in root.findall('.//'+tag('AdditionalDependencies')):
            kept=[]
            for value in (node.text or '').split(';'):
                key=Path(value.strip().strip('"').replace('\\','/')).stem.lower()
                if key in libraries and libraries[key][0] != path:
                    refs.append(libraries[key])
                else: kept.append(value)
            node.text=';'.join(kept)
        existing={ (path.parent / ref.get('Include')).resolve() for ref in root.findall('.//'+tag('ProjectReference')) }
        refs=[(dep,guid) for dep,guid in dict.fromkeys(refs) if dep.resolve() not in existing]
        if refs:
            group=ET.SubElement(root,tag('ItemGroup'))
            for dep,depGuid in sorted(set(refs)):
                ref=ET.SubElement(group,tag('ProjectReference'),{'Include':os.path.relpath(dep,path.parent)})
                set_value(ref,'Project',depGuid)
                set_value(ref,'ReferenceOutputAssembly','false')
        write_project(tree,path)


def check_files(projects):
    """Stop if a project uses a file that neither exists nor is written by a build step."""
    files,outputs=[],set()
    for name,rel,_ in projects:
        path=SRC/rel.replace('\\','/')
        if path.resolve().is_relative_to(SRC/'build'): continue
        root=ET.parse(path).getroot()
        for step in root.iter(tag('CustomBuild')):
            for node in step.findall(tag('Outputs')):
                values=(node.text or '').replace('%(Filename)',Path(step.get('Include','')).stem).split(';')
                outputs.update(os.path.normcase(os.path.normpath(path.parent/value.strip())) for value in values if value.strip())
        for kind in ('ClCompile','ClInclude','ResourceCompile','CustomBuild','MASM','Library'):
            for item in root.iter(tag(kind)):
                include=item.get('Include')
                if not include or '$(' in include or '%(' in include: continue
                excluded=[node.text for node in item.findall(tag('ExcludedFromBuild'))]
                if excluded and all(value=='true' for value in excluded): continue
                files.append((name,os.path.normpath(path.parent/include)))
    missing={}
    for name,file in files:
        if not os.path.exists(file) and os.path.normcase(file) not in outputs: missing.setdefault(file,[]).append(name)
    if missing:
        for file,users in sorted(missing.items()): print(f'MISSING {os.path.relpath(file,SRC)} (used by {", ".join(sorted(set(users)))})')
        raise SystemExit(f'ERROR: {len(missing)} source files are missing from this checkout.')


def configure_libraries(platform):
    out = ROOT/'build'
    if platform=='x64':
        out = out/'x64'
    for name in ('protobuf','image-codecs','npsclient','libmad','cinema','localize','vbox3d','vjolt','rmlui'):
        source = SRC/'thirdparty/protobuf-2.3.0' if name=='protobuf' else SRC/'cmake'/name
        dest = out/name/'cmake' if name=='rmlui' else out/name
        options = [CMAKE_DEFAULTS]
        if name in ('libmad','image-codecs','cinema','localize','vbox3d','vjolt'):
            options.append('-DPORTAL2_PUBLISH_PYTHON='+Path(sys.executable).as_posix())
        configure(source, dest, *options, platform=platform)
    return out


def build_protoc():
    # A host executable shared by both target architectures.
    out=SRC/'build/protoc'
    configure(SRC/'cmake/protoc',out,platform='x64')
    subprocess.run([CMAKE,'--build',str(out),'--config','Release','--target','protoc','--parallel','2'],check=True)
    binary=out/'Release/protoc.exe'
    dest=SRC/'devtools/bin/protoc.exe'
    if not dest.is_file() or dest.read_bytes()!=binary.read_bytes():
        shutil.copy2(binary,dest)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--platform',choices=['Win32','x64','all'],default='all')
    args=parser.parse_args()
    build_protoc()
    defines=CUT_DEFINES['slowtime']
    projects_to_generate=list(PROJECTS)
    if find_mfc(): projects_to_generate+=HAMMER
    else: print('WARNING: MFC (Visual Studio Installer: "C++ MFC for latest v143 build tools (x86 & x64)") nije instaliran - Hammer se preskace.')
    # Valve's prebuilt libraries are not in git: connect_dependencies replaces them with the projects
    # that build them, so VPC must not reject them. check_files reports what is really missing.
    subprocess.run([str(SRC/'devtools/bin/vpc.exe'),'/portal2','/f',*['+'+name for name in projects_to_generate],'/mksln','punt_vpc.sln','/nop4add','/nocheckfiles'],cwd=SRC,check=True)
    sln=SRC/'punt_vpc.sln'
    text=sln.read_text(encoding='utf-8-sig').replace('EndProjectProject(', 'EndProject\nProject(')
    projects=re.findall(r'^Project\([^\n]+\) = "([^"]+)", "([^"]+)", "({[^}]+})"',text,re.M)
    if len(projects) != len(projects_to_generate):
        raise RuntimeError(f'VPC generated {len(projects)} of {len(projects_to_generate)} requested projects')
    for name,path,guid in projects:
        modernize(SRC/path,defines)
    out=configure_libraries('Win32')
    win32=external_projects(out)
    connect_dependencies(projects+win32)
    check_files(projects)
    write_solution(SRC/'punt.sln', projects+win32, 'Win32')
    write_debugger_settings()
    if args.platform!='Win32':
        x64=[]
        for name,path,guid in projects:
            project=native64(SRC/path,SRC)
            x64.append((name,str(project.relative_to(SRC)),guid))
        x64.extend(external_projects(configure_libraries('x64')))
        update_references(x64)
        check_files(x64)
        write_solution(SRC/'punt_win64.sln',x64,'x64')
        user=SRC/'launcher_main/launcher_main.vcxproj.user'
        settings=user.read_text().replace('|Win32','|x64').replace('punt.exe','punt_win64.exe')
        user.with_name('launcher_main.x64.vcxproj.user').write_text(settings)
    sln.unlink()


def external_projects(out):
    external_projects=[]
    for name,relative in [('libprotobuf','protobuf/libprotobuf.vcxproj'),
                          ('zlib','image-codecs/zlib.vcxproj'),
                          ('libpng','image-codecs/libpng.vcxproj'),
                          ('vpk','image-codecs/vpk.vcxproj'),
                          ('bspzip','image-codecs/bspzip.vcxproj'),
                          ('motionmapper','image-codecs/motionmapper.vcxproj'),
                          ('hammer_run_map_launcher','image-codecs/hammer_run_map_launcher.vcxproj'),
                          ('npsclient','npsclient/npsclient.vcxproj'),
                          ('localize','localize/localize.vcxproj'),
                          ('binkdec','cinema/binkdec.vcxproj'),
                          ('cinema','cinema/cinema.vcxproj'),
                          ('libmad','libmad/libmad.vcxproj'),
                          ('vaudio_mad','libmad/vaudio_mad.vcxproj'),
                          ('freetype','rmlui/cmake/freetype/freetype.vcxproj'),
                          ('plutovg','rmlui/cmake/lunasvg/plutovg/plutovg.vcxproj'),
                          ('lunasvg','rmlui/cmake/lunasvg/lunasvg.vcxproj'),
                          ('rmlui_core','rmlui/cmake/RmlUi/Source/Core/rmlui_core.vcxproj'),
                          ('rmlui_debugger','rmlui/cmake/RmlUi/Source/Debugger/rmlui_debugger.vcxproj'),
                          ('rmlui_libs','rmlui/cmake/rmlui_libs.vcxproj'),
                          ('vphysics','vjolt/vphysics.vcxproj'),
                          ('Jolt','vjolt/jolt/Jolt.vcxproj'),
                          ('box3d','vbox3d/box3d.vcxproj'),
                          ('qhull','vbox3d/qhull.vcxproj'),
                          ('vphysics_box3d','vbox3d/vphysics_box3d.vcxproj')]:
        project=out/relative
        guid=ET.parse(project).find('.//'+tag('ProjectGuid')).text
        external_projects.append((name,os.path.relpath(project,SRC),guid))
    return external_projects


def update_references(projects):
    # CMake assigns different GUIDs to projects in the x64 build directory.
    guids={(SRC/path).resolve():guid for _,path,guid in projects}
    for path in guids:
        if path.is_relative_to(SRC/'build'):
            continue
        tree=ET.parse(path)
        changed=False
        for ref in tree.iter(tag('ProjectReference')):
            if not ref.get('Include'):
                continue
            guid=guids[(path.parent/ref.get('Include')).resolve()]
            if ref.find(tag('Project')).text!=guid:
                set_value(ref,'Project',guid)
                changed=True
        if changed:
            write_project(tree,path)


def write_solution(sln, projects, platform):
    projects=sorted(projects,key=lambda t:t[0]!='launcher_main')
    text='Microsoft Visual Studio Solution File, Format Version 12.00\n# Visual Studio Version 17\n'
    for name,rel,guid in projects:
        text+=f'Project("{{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}}") = "{name}", "{rel}", "{guid}"\nEndProject\n'
    lines=['Global','\tGlobalSection(SolutionConfigurationPlatforms) = preSolution']
    for cfg in ['Debug','Release']:lines.append(f'\t\t{cfg}|Win32 = {cfg}|Win32')
    lines+=['\tEndGlobalSection','\tGlobalSection(ProjectConfigurationPlatforms) = postSolution']
    for name,path,guid in projects:
        for cfg in ['Debug','Release']:
            lines+=[f'\t\t{guid}.{cfg}|Win32.ActiveCfg = {cfg}|Win32',f'\t\t{guid}.{cfg}|Win32.Build.0 = {cfg}|Win32']
    lines+=['\tEndGlobalSection','EndGlobal','']
    generated=text.rstrip()+'\n'+'\n'.join(lines)
    generated=generated.replace('|Win32','|'+platform)
    if not sln.exists() or sln.read_text(encoding='utf-8')!=generated:
        sln.write_text(generated,encoding='utf-8')
    print(f'Generated {len(projects)} modern projects: {sln}')


if __name__=='__main__':main()
