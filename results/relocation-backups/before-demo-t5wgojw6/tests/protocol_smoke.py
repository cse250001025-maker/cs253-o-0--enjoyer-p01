import subprocess,sys,pathlib
binary=str(pathlib.Path(sys.argv[1]).resolve())
for backend in ('A','B','oracle'):
 r=subprocess.run([binary,'--structure',backend,'--check'],input='T 3\nT 2\nT 4\nE 0 1\nE 1 2\nE 2 0\nQ LEN\nE 2147483648 0\nQ LEN\n',text=True,capture_output=True)
 if r.returncode or r.stdout.splitlines()!=['OK']*5+['CYCLE','LEN 9','BAD','LEN 9']: raise RuntimeError(repr(r))
print('PASS CLI A/B/oracle')
