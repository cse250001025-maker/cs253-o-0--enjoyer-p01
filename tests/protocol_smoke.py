import subprocess,sys,pathlib
binary=str(pathlib.Path(sys.argv[1]).resolve())
for backend in ('A','B','oracle'):
 r=subprocess.run([binary,'--structure',backend,'--check'],input='T 3\nT 2\nT 4\nE 0 1\nE 1 2\nE 2 0\nQ LEN\nE 2147483648 0\nQ LEN\n',text=True,capture_output=True)
 if r.returncode or r.stdout.splitlines()!=['OK']*5+['CYCLE','LEN 9','BAD','LEN 9']: raise RuntimeError(repr(r))
print('PASS CLI A/B/oracle')

# Interactive clients must receive replies without closing stdin (Ctrl+D).
import select
for backend in ('A', 'B', 'oracle'):
 process = subprocess.Popen([binary, '--structure', backend], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
 try:
  process.stdin.write('T 3\n'); process.stdin.flush()
  if not select.select([process.stdout], [], [], 3)[0] or process.stdout.readline() != 'OK\n':
   raise RuntimeError('interactive output did not arrive before EOF: ' + backend)
 finally:
  process.stdin.close(); process.wait(timeout=3)
print('PASS immediate interactive replies A/B/oracle')
