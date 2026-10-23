// Headless Ghidra script: list every INT / IN / OUT / far-pointer-to-IVT access and
// the memory blocks (segments) of the current program.
//
// Script arguments:  out=<file>
//
// Output sections:
//   [blocks]  name start end size
//   [insn]    address  function  mnemonic operands  (AH/AL/DX hints from preceding insns)
//@category BiFi2

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.mem.MemoryBlock;

import java.io.FileWriter;
import java.io.PrintWriter;

public class HardwareScan extends GhidraScript {

    @Override
    protected void run() throws Exception {
        String outPath = null;
        for (String a : getScriptArgs()) {
            if (a.startsWith("out=")) {
                outPath = a.substring(4);
            }
        }
        PrintWriter out = outPath != null ? new PrintWriter(new FileWriter(outPath))
                : new PrintWriter(System.out, true);

        out.println("[blocks]");
        for (MemoryBlock b : currentProgram.getMemory().getBlocks()) {
            out.printf("%s %s %s %d%n", b.getName(), b.getStart(), b.getEnd(), b.getSize());
        }

        out.println("[insn]");
        InstructionIterator it = currentProgram.getListing().getInstructions(true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            String m = ins.getMnemonicString().toUpperCase();
            boolean hit = m.equals("INT") || m.startsWith("IN") && (m.equals("IN") || m.equals("INSB")
                    || m.equals("INSW")) || m.startsWith("OUT") || m.equals("CLI") || m.equals("STI")
                    || m.equals("HLT");
            if (!hit) {
                continue;
            }
            Function f = getFunctionContaining(ins.getAddress());
            StringBuilder ctx = new StringBuilder();
            Instruction p = ins.getPrevious();
            for (int i = 0; i < 3 && p != null; i++, p = p.getPrevious()) {
                ctx.insert(0, p.toString() + " ; ");
            }
            out.printf("%s %s %s | %s%n", ins.getAddress(), f == null ? "-" : f.getName(),
                    ins.toString(), ctx);
        }
        out.flush();
        if (outPath != null) {
            out.close();
        }
    }
}
