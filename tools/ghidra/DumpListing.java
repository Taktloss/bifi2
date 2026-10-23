// Headless Ghidra script: Disassembly-Listing je Speicherblock (Segment) in eine Datei.
//
// Argumente: dir=<Ausgabeverzeichnis>  [blocks=<SSSS>,<SSSS>,...]  (Standard: alle Codeblöcke)
// Ausgabe: <dir>/<SSSS>.asm mit Labels, Befehlen, Aufrufzielen (Namen), Referenz-Kommentaren
// und nicht als Code erkannten Bytes als `db`.
//@category BiFi2

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.Symbol;

import java.io.File;
import java.io.FileWriter;
import java.io.PrintWriter;
import java.util.HashSet;
import java.util.Set;

public class DumpListing extends GhidraScript {

    private int curSeg;

    /** Adresse als SSSS:OOOO relativ zum Segment des aktuellen Blocks. */
    private String fmt(Address a) {
        long off = a.getOffset() - (long) curSeg * 16;
        if (off < 0 || off > 0xFFFF) {
            return a.toString();
        }
        return String.format("%04x:%04x", curSeg, off);
    }

    @Override
    protected void run() throws Exception {
        String dir = null;
        Set<String> only = null;
        for (String a : getScriptArgs()) {
            if (a.startsWith("dir=")) {
                dir = a.substring(4);
            } else if (a.startsWith("blocks=")) {
                only = new HashSet<>();
                for (String b : a.substring(7).split(",")) {
                    only.add(b.trim().toLowerCase());
                }
            }
        }
        new File(dir).mkdirs();
        Listing listing = currentProgram.getListing();
        for (MemoryBlock blk : currentProgram.getMemory().getBlocks()) {
            String seg = String.format("%04x", blk.getStart().getAddressSpace() instanceof
                    ghidra.program.model.address.SegmentedAddressSpace
                    ? ((ghidra.program.model.address.SegmentedAddress) blk.getStart()).getSegment() : 0);
            if (only != null && !only.contains(seg)) {
                continue;
            }
            if (only == null && !blk.isExecute()) {
                continue;
            }
            curSeg = Integer.parseInt(seg, 16);
            PrintWriter out = new PrintWriter(new FileWriter(new File(dir, seg.toUpperCase() + ".asm")));
            out.printf("; Block %s %s - %s%n", blk.getName(), blk.getStart(), blk.getEnd());
            Address a = blk.getStart();
            StringBuilder db = new StringBuilder();
            Address dbStart = null;
            while (a != null && a.compareTo(blk.getEnd()) <= 0) {
                CodeUnit cu = listing.getCodeUnitAt(a);
                Symbol[] syms = currentProgram.getSymbolTable().getSymbols(a);
                boolean isLabel = syms.length > 0;
                if (cu instanceof Instruction || isLabel) {
                    if (db.length() > 0) {
                        out.printf("%s  db %s%n", fmt(dbStart), db);
                        db.setLength(0);
                    }
                }
                if (isLabel) {
                    Function f = getFunctionAt(a);
                    if (f != null) {
                        out.println();
                        out.printf("; ---- %s %s%n", f.getName(), f.getPrototypeString(false, false));
                    }
                    StringBuilder xr = new StringBuilder();
                    ReferenceIterator ri = currentProgram.getReferenceManager().getReferencesTo(a);
                    int n = 0;
                    while (ri.hasNext() && n < 8) {
                        Reference r = ri.next();
                        Function g = getFunctionContaining(r.getFromAddress());
                        xr.append(' ').append(g != null ? g.getName() : r.getFromAddress().toString());
                        n++;
                    }
                    out.printf("%s:%s%n", syms[0].getName(), xr.length() > 0 ? "   ; xref" + xr : "");
                }
                if (cu instanceof Instruction) {
                    Instruction ins = (Instruction) cu;
                    StringBuilder c = new StringBuilder();
                    for (Address t : ins.getFlows()) {
                        Function g = getFunctionAt(t);
                        if (g != null && ins.getMnemonicString().startsWith("CALL")) {
                            c.append(" -> ").append(g.getName());
                        }
                    }
                    for (Reference r : ins.getReferencesFrom()) {
                        if (r.isMemoryReference() && !r.getReferenceType().isFlow()) {
                            Symbol s = currentProgram.getSymbolTable().getPrimarySymbol(r.getToAddress());
                            if (s != null) {
                                c.append(" [").append(s.getName()).append(']');
                            }
                        }
                    }
                    out.printf("%s  %-40s%s%n", fmt(a), ins.toString(), c.length() > 0 ? " ;" + c : "");
                    a = ins.getMaxAddress().next();
                } else {
                    int len = cu != null ? cu.getLength() : 1;
                    for (int i = 0; i < len; i++) {
                        if (dbStart == null || db.length() == 0) {
                            dbStart = a.add(i);
                        }
                        byte b;
                        try {
                            b = currentProgram.getMemory().getByte(a.add(i));
                        } catch (Exception e) {
                            b = 0;
                        }
                        db.append(String.format("%02x ", b & 0xFF));
                        if (db.length() >= 48) {
                            out.printf("%s  db %s%n", fmt(dbStart), db);
                            db.setLength(0);
                        }
                    }
                    a = a.add(len);
                }
            }
            if (db.length() > 0) {
                out.printf("%s  db %s%n", fmt(dbStart), db);
            }
            out.close();
        }
    }
}
