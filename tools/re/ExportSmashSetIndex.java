// Ghidra headless post-script: exports the local SmashSet.exe RE index/cache consumed by tools/re/query.py.
// Output goes to the gitignored _re_scratch/ directory passed as the first script argument. See README.md.
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.decompiler.DecompiledFunction;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.ExternalLocation;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;

import java.io.BufferedWriter;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStreamWriter;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

public class ExportSmashSetIndex extends GhidraScript {

    private static final long GAME_RANGE_START = 0x00401000L;
    private static final long GAME_RANGE_END = 0x00455000L;
    private static final int DECOMPILE_TIMEOUT_SECS = 15;

    private static String fmtAddr(long offset) {
        return String.format("0x%08x", offset & 0xFFFFFFFFL);
    }

    private static String fmtAddr(Address addr) {
        if (addr == null) {
            return "null";
        }
        return fmtAddr(addr.getOffset());
    }

    private static String jsonEscape(String s) {
        if (s == null) {
            return "null";
        }
        StringBuilder sb = new StringBuilder(s.length() + 16);
        sb.append('"');
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            switch (c) {
                case '"':
                    sb.append("\\\"");
                    break;
                case '\\':
                    sb.append("\\\\");
                    break;
                case '\b':
                    sb.append("\\b");
                    break;
                case '\f':
                    sb.append("\\f");
                    break;
                case '\n':
                    sb.append("\\n");
                    break;
                case '\r':
                    sb.append("\\r");
                    break;
                case '\t':
                    sb.append("\\t");
                    break;
                default:
                    if (c < 0x20) {
                        sb.append(String.format("\\u%04x", (int) c));
                    } else {
                        sb.append(c);
                    }
                    break;
            }
        }
        sb.append('"');
        return sb.toString();
    }

    private static BufferedWriter openUtf8Writer(File file) throws IOException {
        return new BufferedWriter(
            new OutputStreamWriter(new FileOutputStream(file), StandardCharsets.UTF_8));
    }

    private static void writeStringArray(BufferedWriter w, List<String> items) throws IOException {
        w.write('[');
        for (int i = 0; i < items.size(); i++) {
            if (i > 0) {
                w.write(", ");
            }
            w.write(jsonEscape(items.get(i)));
        }
        w.write(']');
    }

    private List<String> sortedFunctionAddresses(Set<Function> funcs) {
        List<String> addrs = new ArrayList<>();
        if (funcs == null) {
            return addrs;
        }
        for (Function f : funcs) {
            addrs.add(fmtAddr(f.getEntryPoint()));
        }
        Collections.sort(addrs);
        return addrs;
    }

    private void exportSegments(File outFile) throws IOException {
        MemoryBlock[] blocks = currentProgram.getMemory().getBlocks();
        try (BufferedWriter w = openUtf8Writer(outFile)) {
            w.write("[\n");
            for (int i = 0; i < blocks.length; i++) {
                MemoryBlock b = blocks[i];
                long start = b.getStart().getOffset();
                long endExcl = b.getEnd().getOffset() + 1L;
                w.write("  {");
                w.write("\"name\": " + jsonEscape(b.getName()) + ", ");
                w.write("\"start\": " + jsonEscape(fmtAddr(start)) + ", ");
                w.write("\"end\": " + jsonEscape(fmtAddr(endExcl)) + ", ");
                w.write("\"size\": " + b.getSize() + ", ");
                w.write("\"read\": " + b.isRead() + ", ");
                w.write("\"write\": " + b.isWrite() + ", ");
                w.write("\"execute\": " + b.isExecute() + ", ");
                w.write("\"initialized\": " + b.isInitialized());
                w.write("}");
                if (i + 1 < blocks.length) {
                    w.write(",");
                }
                w.write("\n");
            }
            w.write("]\n");
        }
    }

    private void exportStrings(File outFile, FunctionManager fm) throws IOException {
        Charset ms932 = Charset.forName("MS932");
        DataIterator dit = currentProgram.getListing().getDefinedData(true);

        List<String> entries = new ArrayList<>();
        while (dit.hasNext() && !monitor.isCancelled()) {
            Data d = dit.next();
            if (!d.hasStringValue()) {
                continue;
            }
            int len = d.getLength();
            String value;
            try {
                byte[] raw = new byte[len];
                int read = currentProgram.getMemory().getBytes(d.getMinAddress(), raw);
                int trimmed = read;
                while (trimmed > 0 && raw[trimmed - 1] == 0) {
                    trimmed--;
                }
                value = new String(raw, 0, trimmed, ms932);
            } catch (Exception ex) {
                value = d.getDefaultValueRepresentation();
            }

            Set<String> xrefItems = new LinkedHashSet<>();
            ReferenceIterator rit =
                currentProgram.getReferenceManager().getReferencesTo(d.getMinAddress());
            while (rit.hasNext()) {
                Reference ref = rit.next();
                Address from = ref.getFromAddress();
                Function caller = fm.getFunctionContaining(from);
                String funcAddr = (caller != null) ? fmtAddr(caller.getEntryPoint()) : null;
                StringBuilder xb = new StringBuilder();
                xb.append("{\"from\": ").append(jsonEscape(fmtAddr(from)));
                xb.append(", \"func\": ").append(funcAddr != null ? jsonEscape(funcAddr) : "null");
                xb.append("}");
                xrefItems.add(xb.toString());
            }

            StringBuilder eb = new StringBuilder();
            eb.append("  {");
            eb.append("\"address\": ").append(jsonEscape(fmtAddr(d.getMinAddress()))).append(", ");
            eb.append("\"length\": ").append(len).append(", ");
            eb.append("\"value\": ").append(jsonEscape(value)).append(", ");
            eb.append("\"xrefs\": [");
            int idx = 0;
            for (String x : xrefItems) {
                if (idx > 0) {
                    eb.append(", ");
                }
                eb.append(x);
                idx++;
            }
            eb.append("]}");
            entries.add(eb.toString());
        }

        try (BufferedWriter w = openUtf8Writer(outFile)) {
            w.write("[\n");
            for (int i = 0; i < entries.size(); i++) {
                w.write(entries.get(i));
                if (i + 1 < entries.size()) {
                    w.write(",");
                }
                w.write("\n");
            }
            w.write("]\n");
        }
        println("Exported " + entries.size() + " strings.");
    }

    private void exportImports(File outFile, FunctionManager fm) throws Exception {
        FunctionIterator extIt = fm.getExternalFunctions();
        List<String> entries = new ArrayList<>();
        while (extIt.hasNext() && !monitor.isCancelled()) {
            Function ext = extIt.next();
            ExternalLocation loc = ext.getExternalLocation();
            String lib = (loc != null) ? loc.getLibraryName() : "";
            String sym = ext.getName();

            Set<String> callerSet = new LinkedHashSet<>();
            for (Function caller : ext.getCallingFunctions(monitor)) {
                if (caller.isThunk()) {
                    callerSet.add(fmtAddr(caller.getEntryPoint()));
                    for (Function thunkCaller : caller.getCallingFunctions(monitor)) {
                        callerSet.add(fmtAddr(thunkCaller.getEntryPoint()));
                    }
                } else {
                    callerSet.add(fmtAddr(caller.getEntryPoint()));
                }
            }
            List<String> callers = new ArrayList<>(callerSet);
            Collections.sort(callers);

            StringBuilder eb = new StringBuilder();
            eb.append("  {");
            eb.append("\"library\": ").append(jsonEscape(lib)).append(", ");
            eb.append("\"name\": ").append(jsonEscape(sym)).append(", ");
            eb.append("\"address\": ").append(jsonEscape(fmtAddr(ext.getEntryPoint()))).append(", ");
            eb.append("\"callers\": [");
            for (int i = 0; i < callers.size(); i++) {
                if (i > 0) {
                    eb.append(", ");
                }
                eb.append(jsonEscape(callers.get(i)));
            }
            eb.append("]}");
            entries.add(eb.toString());
        }

        try (BufferedWriter w = openUtf8Writer(outFile)) {
            w.write("[\n");
            for (int i = 0; i < entries.size(); i++) {
                w.write(entries.get(i));
                if (i + 1 < entries.size()) {
                    w.write(",");
                }
                w.write("\n");
            }
            w.write("]\n");
        }
        println("Exported " + entries.size() + " external imports.");
    }

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args == null || args.length == 0) {
            throw new IllegalArgumentException(
                "Usage: -postScript ExportSmashSetIndex.java <absolute path to _re_scratch>");
        }
        String basePath = args[0];

        File outRoot = new File(basePath);
        File indexDir = new File(outRoot, "index");
        File decompDir = new File(outRoot, "decompiled");
        File gameDecompDir = new File(decompDir, "game");
        if (!indexDir.exists() && !indexDir.mkdirs()) {
            throw new IOException("Failed to create index dir: " + indexDir);
        }
        if (!gameDecompDir.exists() && !gameDecompDir.mkdirs()) {
            throw new IOException("Failed to create decomp dir: " + gameDecompDir);
        }

        FunctionManager fm = currentProgram.getFunctionManager();
        exportSegments(new File(indexDir, "segments.json"));
        exportStrings(new File(indexDir, "strings.json"), fm);
        exportImports(new File(indexDir, "imports.json"), fm);

        DecompInterface decomp = new DecompInterface();
        DecompileOptions opts = new DecompileOptions();
        decomp.setOptions(opts);
        decomp.setSimplificationStyle("decompile");
        if (!decomp.openProgram(currentProgram)) {
            throw new RuntimeException("Failed to open program in DecompInterface");
        }

        int totalFunctions = 0;
        int gameRangeFunctions = 0;
        int decompiledOk = 0;
        int decompiledFailed = 0;
        List<String> failedAddresses = new ArrayList<>();
        List<String> functionEntries = new ArrayList<>();

        try {
            FunctionIterator fit = fm.getFunctions(true);
            while (fit.hasNext() && !monitor.isCancelled()) {
                Function func = fit.next();
                totalFunctions++;

                long addrOff = func.getEntryPoint().getOffset();
                String addrStr = fmtAddr(addrOff);
                long bodySize = func.getBody().getNumAddresses();
                String sig = func.getSignature().getPrototypeString();
                boolean isExternal = func.isExternal();
                boolean isThunk = func.isThunk();
                boolean inGameRange =
                    !isExternal && addrOff >= GAME_RANGE_START && addrOff < GAME_RANGE_END;

                if (inGameRange && !isThunk) {
                    gameRangeFunctions++;
                }

                String decompiledRel = null;
                if (inGameRange && !isThunk) {
                    DecompileResults res =
                        decomp.decompileFunction(func, DECOMPILE_TIMEOUT_SECS, monitor);
                    if (res != null && res.decompileCompleted() && res.getDecompiledFunction() != null) {
                        DecompiledFunction df = res.getDecompiledFunction();
                        String fileName = addrStr + ".c";
                        File outC = new File(gameDecompDir, fileName);
                        try (BufferedWriter cw = openUtf8Writer(outC)) {
                            cw.write("// Function: " + func.getName() + " @ " + addrStr
                                + " (size=" + bodySize + ")\n");
                            cw.write("// Signature: " + sig + "\n\n");
                            cw.write(df.getC());
                        }
                        decompiledRel = "decompiled/game/" + fileName;
                        decompiledOk++;
                    } else {
                        decompiledFailed++;
                        failedAddresses.add(addrStr);
                    }
                }

                List<String> callers = sortedFunctionAddresses(func.getCallingFunctions(monitor));
                List<String> callees = sortedFunctionAddresses(func.getCalledFunctions(monitor));

                StringBuilder fb = new StringBuilder();
                fb.append("  {");
                fb.append("\"address\": ").append(jsonEscape(addrStr)).append(", ");
                fb.append("\"name\": ").append(jsonEscape(func.getName())).append(", ");
                fb.append("\"size\": ").append(bodySize).append(", ");
                fb.append("\"signature\": ").append(jsonEscape(sig)).append(", ");
                fb.append("\"is_thunk\": ").append(isThunk).append(", ");
                fb.append("\"is_external\": ").append(isExternal).append(", ");
                fb.append("\"in_game_range\": ").append(inGameRange).append(", ");
                fb.append("\"decompiled_file\": ")
                    .append(decompiledRel != null ? jsonEscape(decompiledRel) : "null")
                    .append(", ");
                fb.append("\"callers\": [");
                for (int i = 0; i < callers.size(); i++) {
                    if (i > 0) {
                        fb.append(", ");
                    }
                    fb.append(jsonEscape(callers.get(i)));
                }
                fb.append("], \"callees\": [");
                for (int i = 0; i < callees.size(); i++) {
                    if (i > 0) {
                        fb.append(", ");
                    }
                    fb.append(jsonEscape(callees.get(i)));
                }
                fb.append("]}");
                functionEntries.add(fb.toString());

                if (totalFunctions % 500 == 0) {
                    println("Processed " + totalFunctions + " functions (" + decompiledOk
                        + " decompiled)...");
                }
            }
        } finally {
            decomp.dispose();
        }

        try (BufferedWriter w = openUtf8Writer(new File(indexDir, "functions.json"))) {
            w.write("[\n");
            for (int i = 0; i < functionEntries.size(); i++) {
                w.write(functionEntries.get(i));
                if (i + 1 < functionEntries.size()) {
                    w.write(",");
                }
                w.write("\n");
            }
            w.write("]\n");
        }

        try (BufferedWriter mw = openUtf8Writer(new File(decompDir, "manifest.json"))) {
            mw.write("{\n");
            mw.write("  \"program_name\": " + jsonEscape(currentProgram.getName()) + ",\n");
            mw.write("  \"executable_sha256\": "
                + jsonEscape(currentProgram.getExecutableSHA256()) + ",\n");
            mw.write("  \"image_base\": "
                + jsonEscape(fmtAddr(currentProgram.getImageBase())) + ",\n");
            mw.write("  \"game_range_start\": " + jsonEscape(fmtAddr(GAME_RANGE_START)) + ",\n");
            mw.write("  \"game_range_end\": " + jsonEscape(fmtAddr(GAME_RANGE_END)) + ",\n");
            mw.write("  \"total_functions\": " + totalFunctions + ",\n");
            mw.write("  \"game_range_functions\": " + gameRangeFunctions + ",\n");
            mw.write("  \"decompiled_ok\": " + decompiledOk + ",\n");
            mw.write("  \"decompiled_failed\": " + decompiledFailed + ",\n");
            mw.write("  \"failed_addresses\": ");
            writeStringArray(mw, failedAddresses);
            mw.write("\n}\n");
        }

        println("Export complete: total_functions=" + totalFunctions
            + ", game_range=" + gameRangeFunctions
            + ", decompiled_ok=" + decompiledOk
            + ", decompiled_failed=" + decompiledFailed);
    }
}
