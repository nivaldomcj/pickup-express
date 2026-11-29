// Ghidra headless post-script: makes functions of code that auto-analysis
// missed because only a vftable points to it, re-runs analysis so their
// callees are found too, then decompiles every function in an address range.
//
//   analyzeHeadless <projdir> <name> -import <exe> -scriptPath tools/re/ghidra \
//     -postScript DecompileVtables.java <outdir> <from> <to> <vtable:slots>...
//
// <vtable:slots>: a vftable address and how many slots to read (e.g.
// 0x43dbb0:12). Every slot pointing into the code section becomes a function.
// Writes <outdir>/<address>.c (pseudocode, with the size and the callers in a
// header comment) and <outdir>/index.tsv (address, size, name). The output is
// derived from the game: keep it in analysis/ (git-ignored).
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;
import java.io.File;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.List;
import java.util.TreeSet;

public class DecompileVtables extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        File out = new File(args[0]);
        out.mkdirs();
        Address from = toAddr(Long.decode(args[1]));
        Address to = toAddr(Long.decode(args[2]));
        MemoryBlock text = currentProgram.getMemory().getBlock(".text");

        List<Address> seeds = new ArrayList<>();
        for (int i = 3; i < args.length; ++i) {
            String[] p = args[i].split(":");
            Address vt = toAddr(Long.decode(p[0]));
            int n = Integer.parseInt(p[1]);
            for (int k = 0; k < n; ++k) {
                Address slot = vt.add(4L * k);
                Address target = toAddr(getInt(slot) & 0xffffffffL);
                if (!text.contains(target)) break;
                seeds.add(target);
            }
        }
        int created = 0;
        for (Address a : seeds) {
            if (getFunctionAt(a) != null) continue;
            if (getInstructionAt(a) == null) disassemble(a);
            CreateFunctionCmd cmd = new CreateFunctionCmd(a);
            if (cmd.applyTo(currentProgram, monitor)) ++created;
            else println("could not create a function at " + a + ": " + cmd.getStatusMsg());
        }
        println("seeds: " + seeds.size() + ", functions created: " + created);
        analyzeChanges(currentProgram);

        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        TreeSet<Address> done = new TreeSet<>();
        try (PrintWriter index = new PrintWriter(new File(out, "index.tsv"))) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(new AddressSet(from, to), true)) {
                Address a = f.getEntryPoint();
                if (!done.add(a)) continue;
                long size = f.getBody().getNumAddresses();
                StringBuilder callers = new StringBuilder();
                for (Reference r : getReferencesTo(a)) {
                    Function c = getFunctionContaining(r.getFromAddress());
                    callers.append(' ').append(c != null ? c.getName() : r.getFromAddress().toString());
                }
                DecompileResults res = dec.decompileFunction(f, 120, monitor);
                String code = res.decompileCompleted() ? res.getDecompiledFunction().getC() : "// decompile failed: " + res.getErrorMessage() + "\n";
                try (PrintWriter w = new PrintWriter(new File(out, "0x" + a.toString().replaceFirst("^0+", "") + ".c"))) {
                    w.println("// " + f.getName() + " at 0x" + a + ", " + size + " bytes; referenced from:" + callers);
                    w.print(code);
                }
                index.println("0x" + a + "\t" + size + "\t" + f.getName());
            }
        }
        dec.dispose();
        println("decompiled: " + done.size());
    }
}
