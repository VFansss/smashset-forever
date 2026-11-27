(() => {
  "use strict";

  const DB_NAME = "smashset_forever_assets_v1";
  const DB_STORE = "archives";
  const DB_KEY = "user_smashset_zip";
  const SAVE_DIR = "/storage/smashset-forever/SmashSetForever/Save";

  const dom = {
    title: document.getElementById("app-title"),
    versionBadge: document.getElementById("version-badge"),
    licenseBadge: document.getElementById("license-badge"),
    privateBadge: document.getElementById("private-badge"),
    statusPill: document.getElementById("status-pill"),
    gamepadPill: document.getElementById("gamepad-pill"),
    btnFullscreen: document.getElementById("btn-fullscreen"),
    btnExportSaves: document.getElementById("btn-export-saves"),
    btnImportSaves: document.getElementById("btn-import-saves"),
    importSavesInput: document.getElementById("import-saves-input"),
    overlay: document.getElementById("onboarding-overlay"),
    dropzone: document.getElementById("dropzone"),
    zipInput: document.getElementById("zip-file-input"),
    zipStatus: document.getElementById("zip-status"),
    rememberZip: document.getElementById("remember-zip"),
    btnClearZip: document.getElementById("btn-clear-zip"),
    btnStart: document.getElementById("btn-start"),
    btnStartDiagnostic: document.getElementById("btn-start-diagnostic"),
    downloadLinksList: document.getElementById("download-links-list"),
    projectLinksList: document.getElementById("project-links-list"),
    consoleLog: document.getElementById("console-log"),
    tickCounter: document.getElementById("tick-counter"),
    canvas: document.getElementById("canvas"),
  };

  let wasmModule = null;
  let gameRunning = false;
  let selectedZipName = "";
  let selectedZipBytes = null;
  let telemetryTimer = null;

  function setStatus(text, ready = false) {
    dom.statusPill.textContent = text;
    dom.statusPill.classList.toggle("pill-ready", ready);
  }

  function appendLog(line) {
    const clean = String(line ?? "");
    dom.consoleLog.textContent += clean + "\n";
    dom.consoleLog.scrollTop = dom.consoleLog.scrollHeight;
  }

  function openAssetDb() {
    return new Promise((resolve, reject) => {
      if (!("indexedDB" in window)) {
        resolve(null);
        return;
      }
      const req = indexedDB.open(DB_NAME, 1);
      req.onupgradeneeded = () => {
        const db = req.result;
        if (!db.objectStoreNames.contains(DB_STORE)) {
          db.createObjectStore(DB_STORE);
        }
      };
      req.onsuccess = () => resolve(req.result);
      req.onerror = () => reject(req.error);
    });
  }

  async function loadCachedZip() {
    try {
      const db = await openAssetDb();
      if (!db) return null;
      return await new Promise((resolve) => {
        const tx = db.transaction(DB_STORE, "readonly");
        const req = tx.objectStore(DB_STORE).get(DB_KEY);
        req.onsuccess = () => resolve(req.result || null);
        req.onerror = () => resolve(null);
      });
    } catch {
      return null;
    }
  }

  async function saveCachedZip(name, bytes) {
    try {
      const db = await openAssetDb();
      if (!db) return;
      await new Promise((resolve) => {
        const tx = db.transaction(DB_STORE, "readwrite");
        tx.objectStore(DB_STORE).put({ name, bytes }, DB_KEY);
        tx.oncomplete = () => resolve();
        tx.onerror = () => resolve();
      });
    } catch {
      // Best-effort browser cache.
    }
  }

  async function clearCachedZip() {
    try {
      const db = await openAssetDb();
      if (!db) return;
      await new Promise((resolve) => {
        const tx = db.transaction(DB_STORE, "readwrite");
        tx.objectStore(DB_STORE).delete(DB_KEY);
        tx.oncomplete = () => resolve();
        tx.onerror = () => resolve();
      });
    } catch {
      // Ignore storage errors.
    }
  }

  function crc32(bytes) {
    let crc = 0xffffffff;
    for (let i = 0; i < bytes.length; i++) {
      crc ^= bytes[i];
      for (let b = 0; b < 8; b++) {
        crc = (crc & 1) !== 0 ? 0xedb88320 ^ (crc >>> 1) : crc >>> 1;
      }
    }
    return (crc ^ 0xffffffff) >>> 0;
  }

  function buildStoreZip(files) {
    const encoder = new TextEncoder();
    const parts = [];
    const central = [];
    let offset = 0;

    for (const file of files) {
      const nameBytes = encoder.encode(file.name);
      const data = file.bytes;
      const crc = crc32(data);

      const lh = new Uint8Array(30 + nameBytes.length);
      const lv = new DataView(lh.buffer);
      lv.setUint32(0, 0x04034b50, true);
      lv.setUint16(4, 20, true);
      lv.setUint16(6, 0, true);
      lv.setUint16(8, 0, true);
      lv.setUint32(14, crc, true);
      lv.setUint32(18, data.length, true);
      lv.setUint32(22, data.length, true);
      lv.setUint16(26, nameBytes.length, true);
      lh.set(nameBytes, 30);

      parts.push(lh, data);

      const ch = new Uint8Array(46 + nameBytes.length);
      const cv = new DataView(ch.buffer);
      cv.setUint32(0, 0x02014b50, true);
      cv.setUint16(4, 20, true);
      cv.setUint16(6, 20, true);
      cv.setUint16(10, 0, true);
      cv.setUint32(16, crc, true);
      cv.setUint32(20, data.length, true);
      cv.setUint32(24, data.length, true);
      cv.setUint16(28, nameBytes.length, true);
      cv.setUint32(42, offset, true);
      ch.set(nameBytes, 46);
      central.push(ch);

      offset += lh.length + data.length;
    }

    const cdSize = central.reduce((acc, item) => acc + item.length, 0);
    const eocd = new Uint8Array(22);
    const ev = new DataView(eocd.buffer);
    ev.setUint32(0, 0x06054b50, true);
    ev.setUint16(8, files.length, true);
    ev.setUint16(10, files.length, true);
    ev.setUint32(12, cdSize, true);
    ev.setUint32(16, offset, true);

    return new Blob([...parts, ...central, eocd], { type: "application/zip" });
  }

  async function loadProjectMetadata() {
    try {
      let meta = window.SMASHSET_PROJECT_INFO;
      if (!meta) {
        const resp = await fetch("./project_info.json", { cache: "no-store" });
        if (!resp.ok) return;
        meta = await resp.json();
      }
      if (meta.name) dom.title.textContent = meta.name;
      if (meta.version) dom.versionBadge.textContent = `v${meta.version}`;
      if (meta.license) dom.licenseBadge.textContent = meta.license;

      const links = Array.isArray(meta.links) ? meta.links : [];
      const downloads = links.filter((l) => l.type === "download");
      const others = links.filter((l) => l.type !== "download");

      dom.downloadLinksList.innerHTML = "";
      for (const link of downloads) {
        const li = document.createElement("li");
        const a = document.createElement("a");
        a.href = link.url;
        a.target = "_blank";
        a.rel = "noopener noreferrer";
        a.textContent = link.name;
        li.appendChild(a);
        if (link.note) {
          li.appendChild(document.createTextNode(` — ${link.note}`));
        }
        dom.downloadLinksList.appendChild(li);
      }
      if (downloads.length === 0) {
        dom.downloadLinksList.innerHTML = "<li>No download links configured.</li>";
      }

      dom.projectLinksList.innerHTML = "";
      for (const link of others) {
        const span = document.createElement("span");
        const tag = document.createElement("strong");
        tag.textContent = `[${link.type}] `;
        const a = document.createElement("a");
        a.href = link.url;
        a.target = "_blank";
        a.rel = "noopener noreferrer";
        a.textContent = link.name;
        span.appendChild(tag);
        span.appendChild(a);
        dom.projectLinksList.appendChild(span);
      }
    } catch (err) {
      appendLog(`[web] Failed to load project_info.json: ${err}`);
    }
  }

  function refreshLaunchButtons() {
    const ready = wasmModule !== null && !gameRunning;
    const isPrivate = wasmModule !== null && wasmModule._smashset_web_is_private_bundle() === 1;
    dom.btnStart.disabled = !ready || (!isPrivate && selectedZipBytes === null);
    dom.btnStart.textContent =
      isPrivate && selectedZipBytes === null ? "Start Built-in Private Bundle" : "Start Game";
    dom.btnStartDiagnostic.disabled = !ready;
  }

  async function acceptZipFile(file) {
    if (!file) return;
    const buffer = await file.arrayBuffer();
    const bytes = new Uint8Array(buffer);
    selectedZipName = file.name;
    selectedZipBytes = bytes;
    const kb = (bytes.byteLength / 1024).toFixed(1);
    dom.zipStatus.textContent = `Ready: ${file.name} (${kb} KB)`;
    if (dom.rememberZip.checked) {
      await saveCachedZip(file.name, bytes);
      dom.btnClearZip.classList.remove("hidden");
    }
    refreshLaunchButtons();
  }

  function startRuntime(useZipBytes) {
    if (!wasmModule || gameRunning) return;
    gameRunning = true;
    dom.overlay.classList.add("hidden");
    dom.btnFullscreen.disabled = false;
    dom.btnExportSaves.disabled = false;
    dom.btnImportSaves.disabled = false;
    refreshLaunchButtons();

    const argv = [];
    if (useZipBytes && selectedZipBytes) {
      try {
        wasmModule.FS.mkdirTree("/assets");
        wasmModule.FS.writeFile("/assets/SmashSet.zip", selectedZipBytes);
        argv.push("--data-dir", "/assets/SmashSet.zip");
      } catch (err) {
        appendLog(`[web] Failed staging ZIP in MEMFS: ${err}`);
      }
    }

    setStatus("Running", true);
    dom.canvas.focus();
    try {
      wasmModule.callMain(argv);
    } catch (err) {
      appendLog(`[web] callMain exception: ${err}`);
      setStatus("Stopped", false);
    }

    if (telemetryTimer !== null) clearInterval(telemetryTimer);
    telemetryTimer = setInterval(() => {
      if (!wasmModule) return;
      const ticks = wasmModule._smashset_web_get_tick_count();
      dom.tickCounter.textContent = `tick ${ticks}`;
    }, 250);
  }

  function updateGamepadPill() {
    const pads = navigator.getGamepads ? Array.from(navigator.getGamepads()).filter(Boolean) : [];
    dom.gamepadPill.textContent = pads.length > 0 ? `Gamepad: ${pads.length} connected` : "Gamepad: None";
    dom.gamepadPill.classList.toggle("pill-ready", pads.length > 0);
  }

  function bindUiEvents() {
    dom.dropzone.addEventListener("click", () => dom.zipInput.click());
    dom.dropzone.addEventListener("keydown", (ev) => {
      if (ev.key === "Enter" || ev.key === " ") {
        ev.preventDefault();
        dom.zipInput.click();
      }
    });
    dom.zipInput.addEventListener("change", () => {
      if (dom.zipInput.files && dom.zipInput.files[0]) {
        acceptZipFile(dom.zipInput.files[0]);
      }
    });

    dom.dropzone.addEventListener("dragover", (ev) => {
      ev.preventDefault();
      dom.dropzone.classList.add("drag-over");
    });
    dom.dropzone.addEventListener("dragleave", () => dom.dropzone.classList.remove("drag-over"));
    dom.dropzone.addEventListener("drop", (ev) => {
      ev.preventDefault();
      dom.dropzone.classList.remove("drag-over");
      const file = ev.dataTransfer && ev.dataTransfer.files && ev.dataTransfer.files[0];
      if (file) acceptZipFile(file);
    });

    dom.btnClearZip.addEventListener("click", async () => {
      await clearCachedZip();
      selectedZipName = "";
      selectedZipBytes = null;
      dom.zipInput.value = "";
      dom.zipStatus.textContent = "Saved browser archive cleared.";
      dom.btnClearZip.classList.add("hidden");
      refreshLaunchButtons();
    });

    dom.btnStart.addEventListener("click", () => {
      const isPrivate = wasmModule && wasmModule._smashset_web_is_private_bundle() === 1;
      startRuntime(selectedZipBytes !== null || !isPrivate);
    });
    dom.btnStartDiagnostic.addEventListener("click", () => startRuntime(false));

    dom.btnFullscreen.addEventListener("click", () => {
      if (document.fullscreenElement) {
        document.exitFullscreen().catch(() => {});
      } else if (dom.canvas.requestFullscreen) {
        dom.canvas.requestFullscreen().catch(() => {});
      }
    });

    dom.btnExportSaves.addEventListener("click", () => {
      if (!wasmModule || !gameRunning) return;
      wasmModule._smashset_web_flush_saves();
      try {
        const entries = wasmModule.FS.readdir(SAVE_DIR).filter((n) => n !== "." && n !== "..");
        const packed = [];
        for (const name of entries) {
          const full = `${SAVE_DIR}/${name}`;
          const stat = wasmModule.FS.stat(full);
          if (wasmModule.FS.isFile(stat.mode)) {
            packed.push({ name: `Save/${name}`, bytes: wasmModule.FS.readFile(full) });
          }
        }
        if (packed.length === 0) {
          appendLog("[web] No save files exist under IDBFS yet.");
          return;
        }
        const blob = buildStoreZip(packed);
        const url = URL.createObjectURL(blob);
        const a = document.createElement("a");
        a.href = url;
        a.download = "smashset-forever-saves.zip";
        document.body.appendChild(a);
        a.click();
        a.remove();
        URL.revokeObjectURL(url);
        appendLog(`[web] Exported ${packed.length} save file(s) to smashset-forever-saves.zip`);
      } catch (err) {
        appendLog(`[web] Save export failed: ${err}`);
      }
    });

    dom.btnImportSaves.addEventListener("click", () => dom.importSavesInput.click());
    dom.importSavesInput.addEventListener("change", async () => {
      if (!wasmModule || !gameRunning || !dom.importSavesInput.files?.length) return;
      try {
        wasmModule.FS.mkdirTree(SAVE_DIR);
        let imported = 0;
        for (const file of dom.importSavesInput.files) {
          const bytes = new Uint8Array(await file.arrayBuffer());
          wasmModule.FS.writeFile(`${SAVE_DIR}/${file.name}`, bytes);
          imported++;
        }
        wasmModule.FS.syncfs(false, (err) => {
          if (err) {
            appendLog(`[web] Save IndexedDB sync error: ${err}`);
          } else {
            appendLog(
              `[web] Imported ${imported} save file(s) into IndexedDB. Reload page to load imported saves.`
            );
          }
        });
      } catch (err) {
        appendLog(`[web] Save import failed: ${err}`);
      }
      dom.importSavesInput.value = "";
    });

    window.addEventListener("keydown", (ev) => {
      if (
        gameRunning &&
        document.activeElement === dom.canvas &&
        ["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", " "].includes(ev.key)
      ) {
        ev.preventDefault();
      }
    });

    window.addEventListener("gamepadconnected", updateGamepadPill);
    window.addEventListener("gamepaddisconnected", updateGamepadPill);
    updateGamepadPill();
  }

  async function init() {
    bindUiEvents();
    await loadProjectMetadata();

    const cached = await loadCachedZip();
    if (cached && cached.bytes instanceof Uint8Array) {
      selectedZipName = cached.name || "SmashSet.zip";
      selectedZipBytes = cached.bytes;
      const kb = (cached.bytes.byteLength / 1024).toFixed(1);
      dom.zipStatus.textContent = `Cached in browser: ${selectedZipName} (${kb} KB)`;
      dom.btnClearZip.classList.remove("hidden");
    }

    if (typeof window.createSmashSetModule !== "function") {
      setStatus("WASM Missing", false);
      appendLog("[web] smashset.js module loader not found.");
      return;
    }

    try {
      wasmModule = await window.createSmashSetModule({
        canvas: dom.canvas,
        noInitialRun: true,
        locateFile: (path) => `./${path}`,
        print: (txt) => appendLog(txt),
        printErr: (txt) => appendLog(`[err] ${txt}`),
      });

      const isPrivate = wasmModule._smashset_web_is_private_bundle() === 1;
      dom.privateBadge.classList.toggle("hidden", !isPrivate);
      setStatus(isPrivate ? "Private Ready" : "Ready", true);
      refreshLaunchButtons();
    } catch (err) {
      setStatus("Load Failed", false);
      appendLog(`[web] Failed to initialize WASM module: ${err}`);
    }
  }

  window.SmashSetWeb = {
    getModule: () => wasmModule,
    isRunning: () => gameRunning,
    getStatus: () => ({
      running: gameRunning,
      zipName: selectedZipName,
      tickCount: wasmModule ? wasmModule._smashset_web_get_tick_count() : 0,
      frameHashHex: wasmModule
        ? "0x" +
          BigInt.asUintN(64, BigInt(wasmModule._smashset_web_get_frame_hash()))
            .toString(16)
            .padStart(16, "0")
        : "0x0000000000000000",
    }),
    startDiagnostic: () => startRuntime(false),
    startWithZipBytes: (name, bytes) => {
      selectedZipName = name;
      selectedZipBytes = bytes;
      startRuntime(true);
    },
  };

  init();
})();
