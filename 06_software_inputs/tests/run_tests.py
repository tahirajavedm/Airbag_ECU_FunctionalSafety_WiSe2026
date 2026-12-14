"""Run from any directory with Python 3 and LLVM-MinGW 20 on PATH."""
from pathlib import Path
import tempfile, subprocess as sp, os, io, zipfile, re
base=Path(__file__).resolve().parents[1]
code=base/"firmware/AirbagECU_In"
os.chdir(code)
rev='4a945571be016c1be274c77078bbcc47478dad45'
def run(*args,**kw):
    return sp.check_output(args,text=True,**kw)
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    data=sp.check_output(['git','archive','--format=zip',rev,'07_software_outputs'],cwd=os.environ.get('ROLE6_REPO',base.parent))
    zipfile.ZipFile(io.BytesIO(data)).extractall(d)
    role=d/'07_software_outputs'
    fw=role/'firmware/AirbagECU_Out'
    flags=['-std=c++11','-O0','-Wall','-Wextra','-Werror','-DROLE6_HOST_TEST','-I.','-I'+str(base/'tests'),'-I'+str(fw),'-I'+str(role/'tests')]
    instr=['-fprofile-instr-generate','-fcoverage-mapping','-fcoverage-mcdc']
    drivers=[]
    log=[' '.join(run('clang++','--version').split()[:3]), 'SWI6 v0.2 | SWD-OUT v0.5 | '+rev,'']
    for name,driver in [('unit','tests.cpp'),('adapter','interface_test.cpp'),('combined','integration.cpp')]:
        wrapper=d/(name+'.cpp')
        wrapper.write_text(f'#define main {name}_tests\n#include "{driver}"\n')
        drivers.append(wrapper)
    main=d/'main.cpp'
    main.write_text('int unit_tests(); int adapter_tests(); int combined_tests();\n'
                    'int main(){return unit_tests() || adapter_tests() || combined_tests();}\n')
    exe=d/'verify.exe'
    run('clang++',*flags,*instr,*drivers,main,'Role6Output.cpp',*fw.glob('*.cpp'),'-o',exe)
    out=run(exe,env=dict(os.environ,LLVM_PROFILE_FILE=str(d/'verify.profraw')))
    print(out,flush=True)
    log.append(out.strip())
    prof=d/'all.profdata'
    run('llvm-profdata','merge','-sparse',*d.glob('*.profraw'),'-o',prof)
    args=[exe,'-instr-profile='+str(prof),'-sources','Inputs.h','DueInputs.h','Role6Output.cpp']
    summary=run('llvm-cov','report','-show-mcdc-summary',*args)
    print(summary)
    detail=run('llvm-cov','show','-show-branches=count','-show-mcdc',*args)
    detail=detail.replace(code.as_posix()+'/', '')
    # Reviewed executable statement starts, excluding braces and declarations
    # without runtime work. Count an if and its same-line body separately.
    mapping={
        'Inputs.h': ([16,21,22,29,34,40,41,42,43,45,46,47,50,55,56,57,58,59,60,61,62,
                      65,66,68,71,74,75,76,77,79,80,81,82,83,84,85,86],[21,66,75,76,77]),
        'DueInputs.h': ([6,9,12],[]),
        'Role6Output.cpp': ([12,13,21,22,23,24,26,27,29,33,37,38,39,40,43,44],[22,43])}
    checks=[]
    for file,(starts,bodies) in mapping.items():
        section=detail.split(file+':\n',1)[1]
        section=re.split(r'(?m)^\S+\.(?:cpp|h):$',section)[0]
        for line in starts:
            assert re.search(rf'(?m)^\s*{line}\|\s*[1-9]',section), (file,line)
            checks.append(f'{file}:{line} executed')
        for line in bodies:
            assert re.search(rf'Branch \({line}:\d+\): \[True: [1-9]',section), (file,line)
            checks.append(f'{file}:{line} guarded body executed')
    report=f'Statement review: {len(checks)}/{len(checks)} executed (host test hook excluded)'
    log.append(report)
    (base/'tests/results/coverage.txt').write_text(summary+'\n'+report+'\n'+'\n'.join(checks)+'\n'+detail,encoding='utf8')
    log.extend(['','Host simulation only. One paired stream feeds two Role 7 OutApp instances.','No physical timing, channel skew or hardware verification.'])
    (base/'tests/results/results.txt').write_text('\n'.join(log)+'\n',encoding='utf8')
