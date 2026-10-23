// Headless Ghidra script: dump the function list and optionally decompile functions.
//
// Script arguments (all optional):
//   out=<file>          output file (default: stdout via println)
//   list                write "address size name signature" for every function
//   decomp=<a>,<b>,...  decompile the functions containing these addresses
//                       (Ghidra address syntax, e.g. 1213:0090)
//   decompall           decompile every function
//
// Example:
//   analyzeHeadless <proj> <name> -process <prog> -noanalysis \
//     -scriptPath tools/ghidra -postScript DumpFunctions.java list decomp=1213:0090 out=x.txt
//@category BiFi2

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

import java.io.FileWriter;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.List;

public class DumpFunctions extends GhidraScript {

    @Override
    protected void run() throws Exception {
        String outPath = null;
        boolean list = false;
        boolean decompAll = false;
        List<String> targets = new ArrayList<>();
        for (String a : getScriptArgs()) {
            if (a.startsWith("out=")) {
                outPath = a.substring(4);
            } else if (a.equals("list")) {
                list = true;
            } else if (a.equals("decompall")) {
                decompAll = true;
            } else if (a.startsWith("decomp=")) {
                for (String t : a.substring(7).split(",")) {
                    targets.add(t.trim());
                }
            }
        }
        PrintWriter out = outPath != null ? new PrintWriter(new FileWriter(outPath))
                : new PrintWriter(System.out, true);

        if (list) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                out.printf("%s %6d %s | %s%n", f.getEntryPoint(), f.getBody().getNumAddresses(),
                        f.getName(), f.getPrototypeString(false, false));
            }
        }

        List<Function> toDecompile = new ArrayList<>();
        if (decompAll) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                toDecompile.add(f);
            }
        }
        for (String t : targets) {
            Address addr = toAddr(t);
            Function f = addr == null ? null : getFunctionContaining(addr);
            if (f == null) {
                out.println("// no function at " + t);
                continue;
            }
            toDecompile.add(f);
        }
        if (!toDecompile.isEmpty()) {
            DecompInterface di = new DecompInterface();
            di.openProgram(currentProgram);
            for (Function f : toDecompile) {
                DecompileResults r = di.decompileFunction(f, 60, monitor);
                out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
                if (r.decompileCompleted()) {
                    out.println(r.getDecompiledFunction().getC());
                } else {
                    out.println("// decompile failed: " + r.getErrorMessage());
                }
            }
            di.dispose();
        }
        out.flush();
        if (outPath != null) {
            out.close();
        }
    }
}
