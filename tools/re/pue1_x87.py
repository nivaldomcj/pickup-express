#!/usr/bin/env python3
"""The x87 arithmetic of a PT-BR/PUE1 function pair, compared as expressions
(ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_x87.py <PT-BR exe> <PUE1 exe> <map.json> <PUE1 address>... [-v] [--all] [--release pue1|pue2]

The two compilers (VC6 build 9044 for PT-BR, 8447 for PUE1) often order the same
floating-point code differently: other stack slots, operands swapped, a product kept
in a register in one and stored in the other. Swapped operands of an add or a multiply
give the same result; a value rounded to float in one and kept at 80 bits in the other
does not. This runs each function once, in address order (jumps ignored: a trace, not
an execution), over a symbolic FPU stack and stack-slot memory, and prints what each
side stores to memory, passes in pushes, compares and returns, as expressions:
F(...) a rounding to float, D(...) to double; + and * with sorted operands. The
effects that differ are listed; none means the arithmetic is the same (branches and
anything outside the x87 code still to be read). Only the effects with float
arithmetic, compares or float returns are compared unless --all. Registers are valued too (loads,
lea of a stack slot, a call's result), so the names do not depend on the registers
the compiler chose. Offsets of `this` and its pointers are printed as they are;
read layout moves with tools/re/pue1_review.py. Standard library plus llvm-objdump.
--release pue2 (10.5.2): the other side is PUE2's (its files given as PUE1's are); only the
labels change, the files come from the arguments."""
import json
import os
import re
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import variant_layout as vl  # noqa: E402
import releases  # noqa: E402

REGS32 = ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp")
MEM = re.compile(r"(?:(byte|word|dword|qword|tbyte) ptr )?\[([^\]]+)\]")


class Image:
    """an exe's data by address: import slots by name, constants by value"""

    def __init__(self, path):
        import struct
        self.struct = struct
        self.b = open(path, "rb").read()
        pe = struct.unpack_from("<I", self.b, 0x3c)[0]
        n = struct.unpack_from("<H", self.b, pe + 6)[0]
        opt = pe + 24
        self.base = struct.unpack_from("<I", self.b, opt + 0x1c)[0]
        self.secs = [struct.unpack_from("<8sIIII", self.b, opt + 0xe0 + 40 * i) for i in range(n)]
        self.data_lo = self.base + self.secs[1][2]  # past .text
        self.imports = {}
        imp_rva = struct.unpack_from("<I", self.b, opt + 0x68)[0]
        d = self.off(self.base + imp_rva)
        while d is not None:
            ilt, _, _, name_rva, iat = struct.unpack_from("<5I", self.b, d)
            if not iat:
                break
            q, slot = self.off(self.base + (ilt or iat)), self.base + iat
            while True:
                e = struct.unpack_from("<I", self.b, q)[0]
                if not e:
                    break
                if e & 0x80000000:
                    nm = f"#{e & 0xffff}"
                else:
                    o = self.off(self.base + e) + 2
                    nm = self.b[o:self.b.index(b"\0", o)].decode("latin-1")
                self.imports[slot] = nm
                q += 4
                slot += 4
            d += 20

    def off(self, va):
        rva = va - self.base
        for _, vs, a, rs, ro in self.secs:
            if a <= rva < a + rs:
                return rva - a + ro
        return None

    def name(self, va, size):
        if va in self.imports:
            return self.imports[va]
        o = self.off(va)
        if o is None or va < self.data_lo:
            return None
        if size == "str":
            if o > 0 and self.b[o - 1] == 0:
                e = self.b.find(b"\0", o)
                t = self.b[o:e]
                if 2 <= len(t) < 200 and all(32 <= c < 127 or c >= 0xa0 or c in (9, 10) for c in t):
                    return '"' + t.decode("latin-1") + '"'
            return None
        if size == "qword":
            return repr(self.struct.unpack_from("<d", self.b, o)[0])
        if size in ("dword", None):
            return repr(self.struct.unpack_from("<f", self.b, o)[0])
        return None


IMG = None
# The image's addresses as text: STR_RE an immediate that may be a string, ADDR_RE any
# code or data address (blanked in call names). tools/re/pue1_cc_x87.py sets them for
# Cc.dll, with CALL_NAME naming a direct call's target (None: "ADDR").
STR_RE = re.compile(r"0x4[34][0-9a-f]{4}")
ADDR_RE = re.compile(r"0x4[0-4][0-9a-f]{4}")
CALL_NAME = None


class Sym:
    def __init__(self):
        self.reg = {r: r + "0" for r in REGS32}
        self.reg["ecx"] = "this"
        self.esp = 0  # bytes below the return address
        self.slots = {}  # esp-relative slot (from entry) -> value
        self.st = []  # FPU stack, top last
        self.fx = []  # effects
        self.calls = 0
        self.pending = []  # esp positions of pushes not yet popped or passed
        self.fresh = 0

    # -- operands --
    def addr(self, expr):
        """('stack', off) for an esp slot, else ('mem', text)"""
        parts = [p.strip() for p in re.split(r"(?=[+-])", expr.replace(" ", "")) if p.strip()]
        base, rest, disp = None, [], 0
        for p in parts:
            sign = -1 if p.startswith("-") else 1
            q = p.lstrip("+-")
            if q.startswith("0x") or q.isdigit():
                disp += sign * int(q, 0)
            elif q == "esp":
                base = "esp"
            elif "*" in q:
                r, k = q.split("*")
                rest.append(f"{k}*{self.reg.get(r, r) if r in self.reg else r}")
            else:
                rest.append(self.reg.get(q, q))
        if base == "esp" and not rest:
            return ("stack", disp - self.esp)
        b = "+".join(rest) if rest else ""
        if base == "esp":
            b = f"stk({-self.esp})+" + b
        return ("mem", f"[{b}{'+' if b and disp >= 0 else ''}{hex(disp) if disp >= 0 else '-' + hex(-disp)}]")

    def load(self, size, a):
        kind, k = a
        if kind == "stack":
            v = self.slots.get(k)
            if v is None:
                v = f"arg{(k - 4) // 4}" if k >= 4 else f"local({k})"
            return v
        mo = re.fullmatch(r"\[(0x[0-9a-f]+)\]", k)
        if mo and IMG:
            nm = IMG.name(int(mo.group(1), 16), size)
            if nm:
                return nm
        return f"{size[0] if size else 'd'}{k}"

    def store(self, a, v, what):
        kind, k = a
        if kind == "stack":
            self.slots[k] = v
        else:
            self.fx.append(f"store {k} = {v}")

    # -- FPU --
    def push(self, v):
        self.st.append(v)

    def pop(self):
        if not self.st:
            self.fresh += 1
            return f"st?{self.fresh}"
        return self.st.pop()

    def sti(self, i):
        while len(self.st) <= i:
            self.fresh += 1
            self.st.insert(0, f"st?{self.fresh}")
        return len(self.st) - 1 - i

    def binop(self, op, a, b):
        if op in ("+", "*"):
            a, b = sorted((a, b))
        return f"({a} {op} {b})"


def lit(t):
    """an immediate: a string by its text"""
    if IMG and STR_RE.fullmatch(t):
        return IMG.name(int(t, 16), "str") or t
    return t


def opd_value(s, size, text):
    m = MEM.search(text)
    if m:
        return s.load(m.group(1) or size, s.addr(m.group(2)))
    return None


def run(ins, lo, hi):
    s = Sym()
    body = [(a, t) for a, t in ins if lo <= a < hi]
    for idx, (a, t) in enumerate(body):
        op, _, rest = t.partition(" ")
        args = [x.strip() for x in re.split(r",(?![^\[]*\])", rest)] if rest else []
        m = MEM.search(rest)
        size = m.group(1) if m else None
        # integer side: just enough to value registers and esp
        if op == "push":
            s.esp += 4
            v = s.reg.get(args[0]) if args[0] in s.reg else (opd_value(s, "dword", args[0]) or lit(args[0]))
            s.slots[-s.esp] = v
            s.pending.append(s.esp)
            continue
        if op == "pop":
            if args[0] in s.reg:
                s.reg[args[0]] = s.slots.get(-s.esp, "pop")
            if s.pending and s.pending[-1] == s.esp:
                s.pending.pop()
            s.esp -= 4
            continue
        if op in ("sub", "add") and args and args[0] == "esp":
            k = int(args[1], 0)
            if op == "sub" and k <= 0x10 and idx > 4:
                # argument space for floats stored with fstp [esp+..]: pushes too
                for _ in range(k // 4):
                    s.esp += 4
                    s.slots.setdefault(-s.esp, "?")
                    s.pending.append(s.esp)
                continue
            s.esp += k if op == "sub" else -k
            s.pending = [x for x in s.pending if x <= s.esp]
            continue
        if op == "call":
            # the arguments: the pushes on top that are not the entry registers' saves
            argpos = []
            for x in reversed(s.pending):
                v = s.slots.get(-x)
                if isinstance(v, str) and re.fullmatch(r"e[a-z]{2}0", v):
                    break
                argpos.append(x)
            pushed = [s.slots.get(-x) for x in argpos]
            s.calls += 1
            tgt = args[0]
            name = re.sub(r"^.*;\s*", "", t) if ";" in t else tgt
            if CALL_NAME and re.fullmatch(r"0x[0-9a-f]+", tgt):
                name = CALL_NAME(int(tgt, 16)) or name
            name = ADDR_RE.sub("ADDR", name)
            if not tgt.startswith("0x") and tgt in s.reg:
                name = f"*{s.reg[tgt]}"
            elif re.fullmatch(r"dword ptr \[0x[0-9a-f]+\]", tgt) and IMG and int(tgt[11:-1], 16) in IMG.imports:
                name = IMG.imports[int(tgt[11:-1], 16)]
            elif "ptr [" in tgt and ";" not in t:
                inner = MEM.search(tgt).group(2)
                base = inner.split("+")[0].strip()
                name = f"vcall({inner.replace(base, s.reg.get(base, base))})"
            # a stack local passed by address (and `this` when it is one) is shown
            # by its first three dwords as stored so far: the slot's offset differs
            # between the builds, what the callee reads from it must not (a vector
            # built in a local, rounded in one build and not the other)
            def deref(p):
                mo = re.fullmatch(r"&local\((-?\d+)\)", str(p))
                if not mo:
                    return str(p)
                k = int(mo.group(1))
                vals = [s.slots.get(k + 4 * i) for i in range(3)]
                vals = ["?" if v is None or re.fullmatch(r"local\(-?\d+\)", str(v)) else str(v) for v in vals]
                return "&{" + ", ".join(vals) + "}"
            this = s.reg.get("ecx", "")
            shown = [deref(p) for p in pushed]
            if str(this).startswith("&local(") and "??1" not in name:  # a destructor's: a reused slot
                shown.insert(0, "this=" + deref(this))
            s.fx.append(f"call {name} ({', '.join(shown)})")
            s.reg["eax"] = f"ret{s.calls}"
            s.reg["ecx"] = s.reg["edx"] = "clobbered"
            # callee-popped arguments (thiscall/stdcall), unless a cdecl's add esp follows
            s.pending = s.pending[: len(s.pending) - len(argpos)]
            nxt = body[idx + 1][1] if idx + 1 < len(body) else ""
            if not nxt.startswith("add esp,"):
                s.esp -= 4 * len(argpos)
            if s.st and ("ftol" in name or name.endswith("ADDR ()") or "43b960" in t or "43c9b6" in t):
                pass
            continue
        if op in ("ret",):
            if s.st:
                s.fx.append(f"return st0 = {s.st[-1]}")
            s.fx.append(f"return eax = {s.reg['eax']}")
            continue
        if op == "mov" and len(args) == 2:
            d, src = args
            if src in s.reg:
                v = s.reg[src]
            elif MEM.search(src):
                v = opd_value(s, "dword", src)
            else:
                v = lit(src)
            if d in s.reg:
                s.reg[d] = v
            elif MEM.search(d):
                s.store(s.addr(MEM.search(d).group(2)), v, "mov")
            continue
        if op == "lea" and len(args) == 2 and args[0] in s.reg:
            kind, k = s.addr(MEM.search(args[1]).group(2))
            s.reg[args[0]] = f"&local({k})" if kind == "stack" else f"&{k}"
            continue
        if op in ("xor",) and len(args) == 2 and args[0] == args[1] and args[0] in s.reg:
            s.reg[args[0]] = "0"
            continue
        if op in ("rep",) and "movs" in rest:
            s.fx.append("rep movs (a copy)")
            continue
        if not op.startswith("f"):
            if args and args[0] in s.reg and op not in ("cmp", "test"):
                s.reg[args[0]] = f"{op}({s.reg[args[0]]})"
            continue
        # -- x87 --
        if op in ("fld", "fild"):
            if args[0].startswith("st("):
                s.push(s.st[s.sti(int(args[0][3:-1]))])
            else:
                v = opd_value(s, size, args[0])
                s.push(f"I({v})" if op == "fild" else v)
        elif op in ("fld1", "fldz", "fldln2", "fldl2e", "fldpi"):
            s.push({"fld1": "1", "fldz": "0", "fldln2": "ln2", "fldl2e": "l2e", "fldpi": "pi"}[op])
        elif op in ("fst", "fstp", "fistp", "fist"):
            if args[0].startswith("st("):
                i = s.sti(int(args[0][3:-1]))
                s.st[i] = s.st[s.sti(0)]
                if op == "fstp":
                    s.pop()
                continue
            v = s.st[s.sti(0)]
            r = {"dword": f"F({v})", "qword": f"D({v})", "tbyte": v}.get(size, v)
            if op.startswith("fist"):
                r = f"int({v})"
            s.store(s.addr(m.group(2)), r, op)
            if op in ("fstp", "fistp"):
                s.pop()
        elif op == "fxch":
            i = s.sti(int(args[0][3:-1]) if args else 1)
            j = s.sti(0)
            s.st[i], s.st[j] = s.st[j], s.st[i]
        elif op == "fchs":
            j = s.sti(0)
            s.st[j] = f"-{s.st[j]}"
        elif op in ("fsqrt", "fabs", "fsin", "fcos", "frndint"):
            j = s.sti(0)
            s.st[j] = f"{op[1:]}({s.st[j]})"
        elif op == "fyl2x":
            x = s.pop()
            y = s.pop()
            s.push(f"({y} * log2({x}))")
        elif op == "fpatan":
            x = s.pop()
            y = s.pop()
            s.push(f"atan2({y}, {x})")
        elif op in ("fcom", "fcomp", "fcompp", "fucom", "fucomp", "fucompp", "ficom", "ficomp"):
            a0 = s.st[s.sti(0)]
            if args and args[0].startswith("st("):
                b0 = s.st[s.sti(int(args[0][3:-1]))]
            elif args:
                b0 = opd_value(s, size, args[0])
            else:
                b0 = s.st[s.sti(1)]
            s.fx.append(f"compare {a0} with {b0}")
            n = 2 if op.endswith("pp") else 1 if op.endswith("p") else 0
            for _ in range(n):
                s.pop()
        elif op == "fstp" or op == "ffree":
            pass
        elif op.rstrip("p") in ("fadd", "fsub", "fsubr", "fmul", "fdiv", "fdivr", "fiadd", "fisub", "fimul", "fidiv"):
            base = op.rstrip("p") if op not in ("fsubrp", "fdivrp") else op[:-1]
            sym = {"add": "+", "sub": "-", "mul": "*", "div": "/"}[re.sub(r"^fi?|r$", "", base)]
            rev = base.endswith("r")
            if not args:  # faddp etc: st(1) op st(0), pop
                a0 = s.st[s.sti(1)]
                b0 = s.st[s.sti(0)]
                v = s.binop(sym, b0, a0) if rev else s.binop(sym, a0, b0)
                s.pop()
                s.st[s.sti(0)] = v
            elif len(args) == 2:  # st(i), st or st, st(i)
                i = int(args[0][3:-1]) if args[0].startswith("st(") else 0
                j = int(args[1][3:-1]) if args[1].startswith("st(") else 0
                di, dj = s.sti(i), s.sti(j)
                v = s.binop(sym, s.st[dj], s.st[di]) if rev else s.binop(sym, s.st[di], s.st[dj])
                s.st[di] = v
                if op.endswith("p"):
                    s.st.pop(s.sti(0))
            else:  # memory operand
                b0 = opd_value(s, size, args[0])
                if base.startswith("fi"):
                    b0 = f"I({b0})"
                j = s.sti(0)
                s.st[j] = s.binop(sym, b0, s.st[j]) if rev else s.binop(sym, s.st[j], b0)
        elif op in ("fnstsw", "fstsw", "fwait", "fnclex", "fldcw", "fnstcw", "fstcw"):
            pass
        else:
            s.fx.append(f"? {t}")
    return s.fx


def main():
    _, args = releases.from_args(sys.argv[1:])
    argv = [a for a in args if a not in ("-v", "--all")]
    verbose = "-v" in args
    pt_exe, ot_exe, map_path = argv[:3]
    m = json.load(open(map_path))
    by = {int(e["address"], 16): e for e in m["functions"]}
    global IMG
    pi, oi = vl.disasm(pt_exe), vl.disasm(ot_exe)
    pimg, oimg = Image(pt_exe), Image(ot_exe)
    for a in (int(x, 16) for x in argv[3:]):
        e = by[a]
        p = int(e["pt"], 16)
        IMG = pimg
        fp = run(pi, p, p + e["pt_size"])
        IMG = oimg
        fo = run(oi, a, a + e["size"])
        if "--all" not in args:
            fl = re.compile(r"F\(|D\(|compare|return st0|\* |/ |sqrt|log2|atan2|I\(")
            fp, fo = [x for x in fp if fl.search(x)], [x for x in fo if fl.search(x)]
        # compared without the stack slots' offsets and the calls' numbering, which
        # differ between the builds for no reason of logic
        def norm(x):
            return re.sub(r"\bret\d+\b", "ret", re.sub(r"\blocal\(-?\d+\)", "local", x))
        fp, fo = [norm(x) for x in fp], [norm(x) for x in fo]
        cp, co = Counter(fp), Counter(fo)
        only_p, only_o = cp - co, co - cp
        print(f"0x{a:x} (PT-BR {e['pt']}): {len(fo)} effects; {'the same' if not only_p and not only_o else 'differ'}")
        for k, n in sorted(only_p.items()):
            print(f"  - {k}" + (f"  x{n}" if n > 1 else ""))
        for k, n in sorted(only_o.items()):
            print(f"  + {k}" + (f"  x{n}" if n > 1 else ""))
        if verbose:
            for k in fo:
                print(f"    {k}")


if __name__ == "__main__":
    main()
