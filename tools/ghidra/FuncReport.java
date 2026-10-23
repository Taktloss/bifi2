// Headless Ghidra script: je Funktion Aufrufe, Aufrufer, referenzierte Strings, Interrupts.
//
// Ausgabeformat (eine Zeile pro Eintrag, Tab-getrennt):
//   F  <entry> <size> <name>
//   C  <entry> <callee entry|?indirekt>
//   S  <entry> <string address> <string text (gekürzt)>
//   I  <entry> <INT nr>
//   D  <entry> <data address>          (sonstige Datenreferenzen ins Datensegment)
// Argumente: out=<file>
//@category BiFi2

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.Reference;

import java.io.FileWriter;
import java.io.PrintWriter;
import java.util.LinkedHashSet;
import java.util.Set;

public class FuncReport extends GhidraScript {

    private String readString(Address a) {
        Memory mem = currentProgram.getMemory();
        StringBuilder sb = new StringBuilder();
        try {
            for (int i = 0; i < 200; i++) {
                int b = mem.getByte(a.add(i)) & 0xFF;
                if (b == 0) {
                    break;
                }
                if (b == '\t' || b == '\n' || b == '\r') {
                    sb.append(' ');
                } else if (b < 0x20 || b == 0x7F) {
                    return null;
                } else if (b >= 0x80) {
                    sb.append(String.format("\\x%02x", b));
                } else {
                    sb.append((char) b);
                }
            }
        } catch (Exception e) {
            return null;
        }
        return sb.length() >= 3 ? sb.toString() : null;
    }

    @Override
    protected void run() throws Exception {
        String outPath = null;
        for (String a : getScriptArgs()) {
            if (a.startsWith("out=")) {
                outPath = a.substring(4);
            }
        }
        PrintWriter out = new PrintWriter(new FileWriter(outPath));
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            Address e = f.getEntryPoint();
            out.printf("F\t%s\t%d\t%s%n", e, f.getBody().getNumAddresses(), f.getName());
            Set<String> lines = new LinkedHashSet<>();
            InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody(), true);
            while (it.hasNext()) {
                Instruction ins = it.next();
                String mn = ins.getMnemonicString();
                if (mn.equals("INT")) {
                    Scalar s = ins.getScalar(0);
                    lines.add("I\t" + e + "\t" + (s != null ? String.format("%02X", s.getUnsignedValue()) : "?"));
                }
                if (mn.startsWith("CALL")) {
                    Address[] flows = ins.getFlows();
                    if (flows.length == 0) {
                        lines.add("C\t" + e + "\t?indirekt");
                    }
                    for (Address t : flows) {
                        Function g = getFunctionAt(t);
                        lines.add("C\t" + e + "\t" + t + (g != null ? "" : "?"));
                    }
                }
                for (Reference r : ins.getReferencesFrom()) {
                    if (!r.isMemoryReference() || r.getReferenceType().isFlow()) {
                        continue;
                    }
                    Address t = r.getToAddress();
                    String s = readString(t);
                    if (s != null) {
                        if (s.length() > 70) {
                            s = s.substring(0, 70) + "…";
                        }
                        lines.add("S\t" + e + "\t" + t + "\t" + s);
                    } else {
                        lines.add("D\t" + e + "\t" + t);
                    }
                }
            }
            for (String l : lines) {
                out.println(l);
            }
        }
        out.close();
    }
}
