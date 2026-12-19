import gdb, os, subprocess, time, ctypes, shutil, threading, pty, select, re
import fcntl, termios, struct

_proc = None
_exe = ""
FLAG = "/tmp/linux-gdb-exit"
_ANSI = re.compile(rb'\x1b\[[0-9;?]*[ -/]*[@-~]|\x1b[()][A-Z0-9]|\x1b[=>]')
_NOISE = re.compile(
    rb'^\s*(Process .* created; pid = \d+|Listening on port \d+|Remote debugging from host .*'
    rb'|Detaching from process \d+|Child exited with status \d+|Child terminated with signal .*)\s*$')

def _pdeathsig():
    ctypes.CDLL("libc.so.6").prctl(1, 9)

def _clean(b):
    return _ANSI.sub(b"", b).replace(b"\x00", b"")

def _pump(fd):
    # copies gdbserver/program output to gdb's terminal, minus gdbserver's own chatter
    buf = b""
    while True:
        try:
            r, _, _ = select.select([fd], [], [], 0.1)
            if not r:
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
            if _NOISE.match(_clean(line).rstrip(b"\r")):
                continue
            try:
                os.write(1, line + b"\n")
            except OSError:
                return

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

def _end_session():
    # tell the placeholder server to exit (that ends the VS Code session),
    # then end gdb a moment later so the adapter sees the server exit first
    try:
        open(FLAG, "w").close()
    except Exception:
        pass
    t = threading.Timer(1.0, lambda: os._exit(0))
    t.daemon = True
    t.start()

def _kill_program():
    try:
        if _proc is not None:
            _proc.kill()
    except Exception:
        pass
    subprocess.call(["pkill", "-KILL", "-x", _exe],
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

class _Exit(gdb.Command):
    def __init__(self, name):
        super().__init__(name, gdb.COMMAND_USER)
    def invoke(self, arg, from_tty):
        _kill_program()
        _end_session()

_Exit("exit")
_Exit("quit")
_Exit("q")

def start_linux(program, port, cwd):
    global _proc, _exe
    if not shutil.which("gdbserver"):
        raise gdb.GdbError("gdbserver not found. Install it: sudo apt install gdbserver")
    _exe = os.path.basename(program)[:15]
    try:
        os.unlink(FLAG)
    except OSError:
        pass
    env = dict(os.environ, LSAN_OPTIONS="verbosity=1:log_threads=1")

    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 50, 2000, 0, 0))
    _proc = subprocess.Popen(
        ["gdbserver", "--once", f"localhost:{port}", program],
        cwd=cwd, env=env, stdout=slave, stderr=slave, preexec_fn=_pdeathsig)
    os.close(slave)
    threading.Thread(target=_pump, args=(master,), daemon=True).start()

    # watchdog: if gdb dies any other way, still end the session
    subprocess.Popen(
        ["sh", "-c",
         f"while kill -0 {os.getpid()} 2>/dev/null; do sleep 0.3; done; touch {FLAG}"],
        start_new_session=True, stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    for _ in range(600):
        if _proc.poll() is not None:
            raise gdb.GdbError("gdbserver exited early with code %s" % _proc.returncode)
        if _listening(port):
            break
        time.sleep(0.05)
    else:
        raise gdb.GdbError("gdbserver never started listening on port %s" % port)

    def on_exit(event):
        t = threading.Timer(0.5, _end_session)
        t.daemon = True
        t.start()

    gdb.events.exited.connect(on_exit)
