#!/usr/bin/env python3
"""Lift the raw SPURS job binaries embedded in Persona 5's EBOOT (no SPU ELF
header) at LS base 0x1000 and emit a table keyed by guest address."""
import sys, os, re, collections, struct, subprocess, json
elf, tools, out = sys.argv[1:4]
sys.path.insert(0, tools)
from wrap_spu_elf import wrap
from find_spu_functions import detect_functions
from spu_disasm import disassemble_spu
import io, contextlib
BASE = 0x1000
d = open(elf, 'rb').read()
ph, n = struct.unpack('>Q', d[0x20:0x28])[0], struct.unpack('>H', d[0x38:0x3A])[0]
segs = []
for i in range(n):
    t, fl, off, va, pa, fs, ms, al = struct.unpack('>IIQQQQQQ', d[ph+i*56:ph+i*56+56])
    if t == 1 and fs: segs.append((va, off, fs))
sig = bytes.fromhex('440128503200008044012850')
eas = []
for va, off, fs in segs:
    p = d.find(sig, off, off+fs)
    while p != -1:
        eas.append((va + p - 0x10 - off, p - 0x10)); p = d.find(sig, p+4, off+fs)
eas = sorted(set(eas))
os.makedirs(out, exist_ok=True)
rows = []; consts = {}; ends = {}


def missed(elf, code, base):
    """Blocks after an unconditional branch that nothing found refers to: the cases
    of a switch whose table is computed. Without an entry they run interpreted."""
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        f = detect_functions(open(elf,'rb').read(), verbose=False)
    b=[]
    for e in (f[0] if isinstance(f,tuple) else f):
        b.append((e['start'],e['end']) if isinstance(e,dict) else tuple(e[:2]))
    b.sort(); top=b[-1][0]
    I={i.addr:i for i in disassemble_spu(code,base)}
    cov=set(); global last_code; last_code=top
    for s,e in b: cov.update(range(s,e,4))
    out=[]; a=base
    while a<top:
        if a in cov: a+=4; continue
        s=a; run=[]
        while a<top and a not in cov: run.append(a); a+=4
        blk=[]; start=None
        for x in run+[None]:
            if x is None: break
            i=I.get(x)
            if start is None:
                if i is None or i.mnemonic in('nop','lnop','stop') or i.mnemonic.startswith('.'): continue
                start=x; bad=False
            if i is None or i.mnemonic.startswith('.'): bad=True
            if i and i.mnemonic in('br','bra','bi'):
                if not bad: out.append(start)
                start=None
        if start is not None and not bad: out.append(start)   # falls into known code
    return out


def prune_calls(s):
    """Around a direct call the register-cached code stores every register it holds and
    loads them all back. The callee, with all it can reach, reads and writes a known few:
    store only what it reads, load only what it writes. Whatever can leave through an
    indirect branch keeps the full set."""
    body = {}
    for m in re.finditer(r'^static void (\w+_rc)\(spu_context\* ctx\) \{\n(.*?)^\}\n', s, re.M | re.S): body[m[1]] = m[2]
    every = frozenset(range(128))
    wr = {n: set(map(int, re.findall(r'ctx->gpr\[(\d+)\](?:\._\w+\[\d\])? = ', b))) for n, b in body.items()}
    # (what a call's own stores and loads mention is not the function's doing: left out below)
    call = re.compile(r'^    ((?:ctx->gpr\[\d+\] = r\d+; ?)+)\n    (ctx->gpr\[\d+\] = spu_link\(0x\w+\); \{[^\n]*? (\w+_rc)\(ctx\); spu_drain_call\(ctx, 0x\w+\);[^\n]*)\n(    (?:r\d+ = ctx->gpr\[\d+\]; ?)+\n)?', re.M)
    rd = {}
    for n, b in body.items():
        # stored, then read by nobody but the reload: what is left are the loads at the entry and plain uses
        t = call.sub(lambda m: '    ' + m[2] + '\n', b)
        t = re.sub(r'ctx->gpr\[\d+\] = r\d+;', '', t)
        rd[n] = set(map(int, re.findall(r'ctx->gpr\[(\d+)\](?! = )', t)))
        if re.search(r'SPU_IB_DISPATCH|spu_indirect_branch|spu_unsupported|gpr\[[^\d]', t): rd[n] = set(every); wr[n] = set(every)
    to = {n: set(re.findall(r'\b(\w+_func_[0-9A-F]{8}_rc)\b', b)) for n, b in body.items()}
    for n in to:
        if to[n] - set(body): rd[n] = set(every); wr[n] = set(every)
    again = True
    while again:
        again = False
        for n in body:
            for k in to[n]:
                if k in body and (not rd[k] <= rd[n] or not wr[k] <= wr[n]): rd[n] |= rd[k]; wr[n] |= wr[k]; again = True
    cut = [0, 0, 0]
    def sub(m):
        r, w = rd.get(m[3], every), wr.get(m[3], every)
        link = int(re.match(r'ctx->gpr\[(\d+)\]', m[2])[1])
        st = re.findall(r'ctx->gpr\[(\d+)\] = r\d+;', m[1]); ld = re.findall(r'r(\d+) = ctx->gpr\[\d+\];', m[4] or '')
        st2 = [x for x in st if int(x) in r]; ld2 = [x for x in ld if int(x) in w or int(x) == link]
        cut[0] += 1; cut[1] += len(st) + len(ld); cut[2] += len(st2) + len(ld2)
        return ('    ' + ' '.join('ctx->gpr[%s] = r%s;' % (x, x) for x in st2) + '\n' if st2 else '') + '    ' + m[2] + '\n' + \
               ('    ' + ' '.join('r%s = ctx->gpr[%s];' % (x, x) for x in ld2) + '\n' if ld2 else '')
    s = call.sub(sub, s)
    print('    %d calls: %d register moves, %d kept' % tuple(cut))
    return s


def specialise(s, least=6):
    """A function that takes shuffle masks in registers its callers load with a
    constant gets a twin with the masks known, entered when they are what they
    always are. In the twin a shuffle is one or two instructions instead of seven."""
    known = {}
    for m in re.finditer(r'^    r(\d+) = (SPU_K\([^)]*\));', s, re.M): known.setdefault(m[1], collections.Counter())[m[2]] += 1
    out, at, n = [], 0, 0
    for m in re.finditer(r'^static void (\w+_rc)\(spu_context\* ctx\) \{\n(.*?)^\}\n', s, re.M | re.S):
        name, body = m[1], m[2]
        uses = collections.Counter(re.findall(r'spu_shufb\(r\d+, r\d+, r(\d+)\)', body))
        regs = [r for r, k in uses.items() if k >= least and r in known and 'r%s = ctx->gpr[%s]' % (r, r) in body.split(';\n    ', 1)[0] + body[:6000]
                and (len(known[r]) == 1 or known[r].most_common(2)[0][1] > known[r].most_common(2)[1][1])]
        if not regs: continue
        val = {r: known[r].most_common(1)[0][0] for r in regs}
        twin = body
        for r in regs: twin = re.sub(r'\br%s = ctx->gpr\[%s\]' % (r, r), 'r%s = %s' % (r, val[r]), twin, count=1)
        test = ' && '.join('spu_same128(ctx->gpr[%s], %s)' % (r, val[r]) for r in regs)
        out += [s[at:m.start()], 'static void %s_k(spu_context* ctx) {\n%s}\n' % (name, twin),
                'static void %s(spu_context* ctx) {\n    if (%s) { SPU_TAILCALL(%s_k(ctx)); }\n%s}\n' % (name, test, name, body)]
        at = m.end(); n += 1
    print('    %d functions with known masks' % n)
    return ''.join(out) + s[at:]


def fold_constants(path, code):
    """A quadword of the image read at a fixed address and written at none is a
    constant of the program (shuffle masks, float tables): give the compiler its
    value instead of a load. Masks only. p5_jobs.c has the list, and spurs_jq_check_consts
    compares it with the local store after a job (SPURS_JOB_CONSTCHECK=1), in case
    a program writes one through a pointer."""
    s = open(path).read()
    rd = re.compile(r'spu_ls_read128_h\(_ls, _rd, ctx, (0x[0-9A-Fa-f]+)\)')
    # any access at a fixed address that is not one of these reads keeps its line out
    other = set()
    for m in re.finditer(r'(?:spu_ls_write|spu_ls_read|spu_stqd|spu_lqd)\w*\((?:_ls, _[rw]d, )?ctx, (0x[0-9A-Fa-f]+)', s):
        if not rd.match(s, m.start()): other.add(int(m[1], 16) & 0x3FFF0)
    used = set()
    def sub(m):
        a = int(m[1], 16) & 0x3FFF0
        if a in other or a < BASE or a + 16 > BASE + len(code): return m[0]
        # shuffle masks alone: a float table folded at compile time would be rounded to
        # nearest, where the SPU (and SPU_FLOAT_RZ) cuts
        q = code[a-BASE:a-BASE+16]
        if not any(q) or any(0x20 <= b < 0x80 for b in q) or not any(0 < b < 0x20 for b in q): return m[0]
        used.add(a)
        return 'SPU_K(0x%08Xu, 0x%08Xu, 0x%08Xu, 0x%08Xu)' % struct.unpack('>4I', code[a-BASE:a-BASE+16])
    s = rd.sub(sub, s)
    i = s.index('\n', s.rindex('#include')) + 1
    s = s[:i] + '#define SPU_K(a, b, c, d) ((u128){ ._u32 = { a, b, c, d } })\n' \
        'static inline int spu_same128(u128 a, u128 b) { return a._u64[0] == b._u64[0] && a._u64[1] == b._u64[1]; }\n' + specialise(prune_calls(s[i:]))
    open(path, 'w').write(s)
    return sorted(used)
# These jobs never enable SPU interrupts and are never compared with the plain lift.
os.environ.setdefault('SPU_RC_NO_REF', '1'); os.environ.setdefault('SPU_RC_NO_IRQ', '1')
for i, (ea, off) in enumerate(eas):
    size = min((eas[i+1][0] - ea) if i+1 < len(eas) else 0x12000, 0x12000)
    code = d[off:off+size]
    name = 'job_%08X' % ea; dd = os.path.join(out, name); os.makedirs(dd, exist_ok=True)
    e = os.path.join(dd, 'job.elf'); open(e, 'wb').write(wrap(code, base=BASE, entry=BASE, symbols=[]))
    gaps = missed(e, code, BASE); ends[name] = last_code - BASE
    r = subprocess.run([sys.executable, os.path.join(tools, 'spu_lifter.py'), '--auto-functions', e,
        '--symbol-prefix', name+'_', '--merge-chunks', '--max-group-insns', '8000', '--byte-idioms', '--output', dd] + (['--extra-funcs', ','.join('0x%X' % a for a in gaps)] if gaps else []) + sys.argv[4:], capture_output=True, text=True)
    if r.returncode: print(name, r.stderr[-600:]); sys.exit(1)
    c = os.path.join(dd, 'spu_recomp.c'); s = open(c).read()
    s = s.replace('../../runtime/spu/', ''); open(c, 'w').write(s)
    consts[name] = fold_constants(c, code)
    fn = '%s_spu_func_%08X' % (name, BASE)
    print(name, size, len(gaps), fn in s, [l for l in r.stdout.splitlines() if 'nsupported' in l or 'TODO' in l or 'unction' in l][:3])
    rows.append((ea, name, fn, 0x7B00 + i))
with open(os.path.join(out, 'p5_jobs.c'), 'w') as f:
    f.write('/* GENERATED by lift_jobs.py */\n#include "spu_workload.h"\nextern void spu_begin_image(int);\n')
    for ea, name, fn, id in rows: f.write('extern void %s(spu_context*);\nextern void %s_spu_recomp_register(void);\n' % (fn, name))
    f.write('extern void spurs_jq_register_consts(int image_id, const uint16_t* lines, int n);\n')
    for ea, name, fn, id in rows:
        if consts[name]: f.write('static const uint16_t k_%s[] = { %s };\n' % (name, ', '.join('0x%X' % (a >> 4) for a in consts[name])))
    f.write('extern void spurs_jq_register_code(int image_id, uint32_t end);\n')
    f.write('extern void spurs_jq_register_lifted(uint32_t ea, spu_lifted_entry_fn fn, int image_id);\n__attribute__((constructor)) static void p5_jobs_ctor(void) {\n')
    for ea, name, fn, id in rows: f.write('    spu_begin_image(%d); %s_spu_recomp_register(); spurs_jq_register_lifted(0x%08Xu, %s, %d);\n' % (id, name, ea, fn, id))
    for ea, name, fn, id in rows:
        if consts[name]: f.write('    spurs_jq_register_consts(%d, k_%s, %d);\n' % (id, name, len(consts[name])))
    # programs that leave their own code alone (SPURS_JOB_CONSTCHECK=1); job_00C7E780 reuses its place
    for ea, name, fn, id in rows:
        if ea in (0x00C5F100, 0x00C9DB00, 0x00CC5A80): f.write('    spurs_jq_register_code(%d, 0x%X);\n' % (id, 0x3000 if ea == 0x00C5F100 else ends[name]))
    f.write('    spu_begin_image(0);\n}\n')
