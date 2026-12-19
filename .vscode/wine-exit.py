import gdb, os, subprocess, time, ctypes, shutil, glob, threading, pty, select, re
import fcntl, termios, struct

_proc = None
_exe = ""
FLAG = "/tmp/wine-gdb-exit"
_ANSI = re.compile(rb'\x1b\[[0-9;?]*[ -/]*[@-~]|\x1b[()][A-Z0-9]|\x1b[=>]')
_NOISE = re.compile(rb'^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{4}: |^\s*WineDbg starting on pid')

def _pdeathsig():
    ctypes.CDLL("libc.so.6").prctl(1, 9)

def _clean(b):
    return _ANSI.sub(b"", b).replace(b"\x00", b"")

def _pump(fd):
    # copies winedbg's output to gdb's terminal, minus Wine's debug chatter
    buf = b""
    skip_blank = False
    while True:
        try:
            r, _, _ = select.select([fd], [], [], 0.1)
            if not r:
                # partial line with no newline yet (e.g. a prompt): show it anyway
                if buf and not _NOISE.match(_clean(buf)):
                    os.write(1, buf)
                    buf = b""
                continue
            data = os.read(fd, 4096)
        except OSError:
            break
        if not data:
            break
        buf += data
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            text = _clean(line).rstrip(b"\r")
            if _NOISE.match(text):
                skip_blank = True
                continue
            if skip_blank and text.strip() == b"":
                skip_blank = False
                continue
            skip_blank = False
            try:
                os.write(1, line + b"\n")
            except OSError:
                return

def _wineserver():
    p = shutil.which("wineserver")
    if p:
        return p
    for pat in ("/usr/lib/wine/wineserver*", "/usr/lib*/wine/wineserver*",
                "/usr/lib/wine/*/wineserver*", "/opt/wine*/bin/wineserver*"):
        for c in sorted(glob.glob(pat)):
            if os.access(c, os.X_OK) and os.path.isfile(c):
                return c
    return None

def _kill_wine():
    ws = _wineserver()
    try:
        if ws:
            subprocess.call([ws, "-k"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            subprocess.call(["pkill", "-x", "wineserver"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except Exception:
        pass

def _listening(port):
    hexport = f"{int(port):04X}"
    for f in ("/proc/net/tcp", "/proc/net/tcp6"):
        try:
            for line in open(f).read().splitlines()[1:]:
                parts = line.split()
                if parts[1].endswith(":" + hexport) and parts[3] == "0A":
                    return True
        except OSError:
            pass
    return False

def _die():
    try:
        if _proc is not None:
            _proc.kill()
    except Exception:
        pass
    _kill_wine()
    try:
        open(FLAG, "w").close()
    except Exception:
        pass
    os._exit(0)

class _Exit(gdb.Command):
    def __init__(self, name):
        super().__init__(name, gdb.COMMAND_USER)
    def invoke(self, arg, from_tty):
        # kill only the program, so winedbg reports a normal exit to gdb
        r = subprocess.call(["pkill", "-KILL", "-x", _exe],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if r != 0:
            _die()
        # safety net if gdb never reports the exit
        t = threading.Timer(3.0, _die)
        t.daemon = True
        t.start()

_Exit("exit")
_Exit("quit")
_Exit("q")

def start_wine(program, port, cwd, close_vscode=False):
    global _proc, _exe
    _exe = os.path.basename(program)[:15]
    try:
        os.unlink(FLAG)
    except OSError:
        pass
    env = dict(os.environ, WINEDEBUG="-all")

    master, slave = pty.openpty()
    # make the pty very wide so Wine never wraps lines
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 50, 2000, 0, 0))
    _proc = subprocess.Popen(
        ["/usr/bin/winedbg", "--gdb", "--no-start", "--port", str(port), program],
        cwd=cwd, env=env, stdout=slave, stderr=slave, preexec_fn=_pdeathsig)
    os.close(slave)
    threading.Thread(target=_pump, args=(master,), daemon=True).start()

    ws = _wineserver()
    wine_cmd = f"'{ws}' -k;" if ws else "pkill -x wineserver;"

    # watchdog: if gdb dies any other way, still clean up and signal the session end
    subprocess.Popen(
        ["sh", "-c",
         f"while kill -0 {os.getpid()} 2>/dev/null; do sleep 0.3; done; {wine_cmd} touch {FLAG}"],
        start_new_session=True, stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    for _ in range(600):
        if _proc.poll() is not None:
            raise gdb.GdbError("winedbg exited early with code %s" % _proc.returncode)
        if _listening(port):
            break
        time.sleep(0.05)
    else:
        raise gdb.GdbError("winedbg never started listening on port %s" % port)

    def on_exit(event):
        # short delay so the adapter receives the exit notification first
        t = threading.Timer(0.5, _die)
        t.daemon = True
        t.start()

    gdb.events.exited.connect(on_exit)
