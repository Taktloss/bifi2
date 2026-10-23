// Pre-Script: Analyse-Option "Aggressive Instruction Finder" einschalten (findet Code,
// der nur über Zeiger/Interruptvektoren erreicht wird, z. B. in den Assembler-Bibliotheken).
//@category BiFi2

import ghidra.app.script.GhidraScript;

public class EnableAggressive extends GhidraScript {
    @Override
    protected void run() throws Exception {
        setAnalysisOption(currentProgram, "Aggressive Instruction Finder", "true");
    }
}
