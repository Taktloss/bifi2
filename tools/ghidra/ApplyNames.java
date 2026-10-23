// Headless Ghidra script (mit re/ghidra.sh -w): Namen, Prototypen und Kommentare aus einer
// Namensdatei (re/symbols/<prog>.names.txt) ins Projekt übernehmen.
//
// Zeilenformat:  SSSS:OOOO  name  [prototyp]  [# kommentar]
//   - Fehlt an der Adresse eine Funktion, wird disassembliert und eine angelegt.
//   - prototyp: C-Signatur, z. B. "int dos_open(char *name, int mode)"; optional.
//   - Name mit Präfix "@" = nur Label (keine Funktion), z. B. für Daten oder Sprungziele.
// Argumente: file=<pfad>
//@category BiFi2

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.ApplyFunctionSignatureCmd;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.app.util.cparser.C.CParserUtils;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.FunctionDefinitionDataType;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.SourceType;

import java.io.BufferedReader;
import java.io.FileReader;

public class ApplyNames extends GhidraScript {

    @Override
    protected void run() throws Exception {
        String file = null;
        for (String a : getScriptArgs()) {
            if (a.startsWith("file=")) {
                file = a.substring(5);
            }
        }
        int ok = 0, warn = 0;
        try (BufferedReader br = new BufferedReader(new FileReader(file))) {
            String line;
            while ((line = br.readLine()) != null) {
                String comment = null;
                int hash = line.indexOf('#');
                if (hash >= 0) {
                    comment = line.substring(hash + 1).trim();
                    line = line.substring(0, hash);
                }
                line = line.trim();
                if (line.isEmpty()) {
                    continue;
                }
                String[] p = line.split("\\s+", 3);
                if (p.length < 2) {
                    continue;
                }
                Address addr = toAddr(p[0]);
                String name = p[1];
                String proto = p.length > 2 ? p[2].trim() : null;
                if (addr == null) {
                    println("WARN Adresse ungültig: " + p[0]);
                    warn++;
                    continue;
                }
                if (name.startsWith("@")) {
                    createLabel(addr, name.substring(1), true, SourceType.USER_DEFINED);
                    if (comment != null && !comment.isEmpty()) {
                        setEOLComment(addr, comment);
                    }
                    ok++;
                    continue;
                }
                Function f = getFunctionAt(addr);
                if (f == null) {
                    if (getInstructionAt(addr) == null) {
                        clearListing(addr);
                        new DisassembleCommand(addr, null, true).applyTo(currentProgram, monitor);
                    }
                    Function owner = getFunctionContaining(addr);
                    if (owner != null && !owner.getEntryPoint().equals(addr)) {
                        // Ghidra hat die Routine einer anderen Funktion zugeschlagen: abtrennen
                        removeFunction(owner);
                        new CreateFunctionCmd(owner.getEntryPoint()).applyTo(currentProgram, monitor);
                    }
                    new CreateFunctionCmd(addr).applyTo(currentProgram, monitor);
                    f = getFunctionAt(addr);
                }
                if (f == null) {
                    println("WARN keine Funktion anlegbar: " + p[0] + " " + name);
                    warn++;
                    continue;
                }
                f.setName(name, SourceType.USER_DEFINED);
                if (proto != null && !proto.isEmpty()) {
                    try {
                        // Aufrufkonvention (z. B. __cdecl16far) vor dem Parsen abtrennen
                        String cc = null;
                        java.util.regex.Matcher m =
                                java.util.regex.Pattern.compile("\\b(__\\w+)\\s+").matcher(proto);
                        if (m.find()) {
                            cc = m.group(1);
                            proto = proto.substring(0, m.start()) + proto.substring(m.end());
                        }
                        FunctionDefinitionDataType sig = CParserUtils.parseSignature(
                                (ghidra.app.services.DataTypeManagerService) null, currentProgram, proto, false);
                        if (sig == null) {
                            throw new Exception("parse");
                        }
                        sig.setName(name);
                        if (cc != null) {
                            sig.setCallingConvention(cc);
                        }
                        new ApplyFunctionSignatureCmd(addr, sig, SourceType.USER_DEFINED)
                                .applyTo(currentProgram, monitor);
                    } catch (Exception e) {
                        println("WARN Prototyp nicht übernommen: " + p[0] + " " + proto);
                        warn++;
                    }
                }
                if (comment != null && !comment.isEmpty()) {
                    f.setComment(comment);
                }
                ok++;
            }
        }
        println("ApplyNames: " + ok + " übernommen, " + warn + " Warnungen");
    }
}
