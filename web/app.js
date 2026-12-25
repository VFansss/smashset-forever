(() => {
  "use strict";

  const DB_NAME = "smashset_forever_assets_v1";
  const DB_STORE = "archives";
  const DB_KEY = "user_smashset_zip";
  const DB_SOUNDFONT_KEY = "soundfont_generaluser_gs_v2_0_3";
  const DEFAULT_SOUNDFONT_URL =
    "https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d5e5efaef08d02be50dcda8d552478fa60/GeneralUser-GS.sf2";
  const DEFAULT_SOUNDFONT_BYTES = 32319396;
  const SOUNDFONT_TMP_PATH = "/tmp/generaluser_gs.sf2";
  const SAVE_MOUNT = "/smashset-forever/saves";
  const SAVE_DIR = "/smashset-forever/saves/Save";
  const MODEM_SAMPLE_RATE = 48000;
  const STORAGE_TEXT = Object.freeze({
    protected: "Storage: protected from automatic cleanup. Clearing this site's data still deletes your saves.",
    "not protected": "Storage: not protected. The browser may delete your saves when space runs low, so export a ZIP backup.",
    unsupported: "Storage: this browser cannot protect it. Export a ZIP backup of your saves.",
  });

  const KNOWN_SAVE_FILES = Object.freeze({
    "gamedata.sav": { canonical: "GameData.sav", exactBytes: 13 },
    "keyconf.sav": { canonical: "KeyConf.sav", exactBytes: 16 },
    "keyitemset.sav": { canonical: "KeyItemSet.sav", exactBytes: 169 },
    "ranking.sav": { canonical: "Ranking.sav", exactBytes: 180 },
    "forever.dat": { canonical: "Forever.dat", minBytes: 1, maxBytes: 65536, isText: true },
  });
  const KNOWN_SAVE_LIST = "GameData.sav, KeyConf.sav, KeyItemSet.sav, Ranking.sav, Forever.dat";

  const dom = {
    title: document.getElementById("app-title"),
    versionBadge: document.getElementById("version-badge"),
    licenseBadge: document.getElementById("license-badge"),
    privateBadge: document.getElementById("private-badge"),
    statusPill: document.getElementById("status-pill"),
    gamepadPill: document.getElementById("gamepad-pill"),
    midiPill: document.getElementById("midi-pill"),
    saveNotice: document.getElementById("save-notice"),
    btnFullscreen: document.getElementById("btn-fullscreen"),
    btnCloseGame: document.getElementById("btn-close-game"),
    fullscreenNote: document.getElementById("fullscreen-note"),
    btnExportSaves: document.getElementById("btn-export-saves"),
    btnImportSaves: document.getElementById("btn-import-saves"),
    importSavesInput: document.getElementById("import-saves-input"),
    saves: document.getElementById("saves"),
    saveModes: document.getElementById("save-modes"),
    saveItems: document.getElementById("save-items"),
    saveConfirm: document.getElementById("save-confirm"),
    saveChanges: document.getElementById("save-changes"),
    btnSendSave: document.getElementById("btn-send-save"),
    btnReceiveSave: document.getElementById("btn-receive-save"),
    btnCancelTransfer: document.getElementById("btn-cancel-transfer"),
    btnResetSave: document.getElementById("btn-reset-save"),
    saveResetConfirm: document.getElementById("save-reset-confirm"),
    saveResetCountdown: document.getElementById("save-reset-countdown"),
    btnCancelReset: document.getElementById("btn-cancel-reset"),
    btnConfirmReset: document.getElementById("btn-confirm-reset"),
    micMonitor: document.getElementById("mic-monitor"),
    micLevel: document.getElementById("mic-level"),
    micReading: document.getElementById("mic-reading"),
    micLock: document.getElementById("mic-lock"),
    overlay: document.getElementById("onboarding-overlay"),
    exitOverlay: document.getElementById("exit-overlay"),
    btnReload: document.getElementById("btn-reload"),
    dropzone: document.getElementById("dropzone"),
    zipInput: document.getElementById("zip-file-input"),
    zipStatus: document.getElementById("zip-status"),
    zipSize: document.getElementById("zip-size"),
    rememberZip: document.getElementById("remember-zip"),
    btnClearZip: document.getElementById("btn-clear-zip"),
    btnStart: document.getElementById("btn-start"),
    btnStartDiagnostic: document.getElementById("btn-start-diagnostic"),
    downloadLinksList: document.getElementById("download-links-list"),
    projectLinksList: document.getElementById("project-links-list"),
    consoleLog: document.getElementById("console-log"),
    tickCounter: document.getElementById("tick-counter"),
    canvas: document.getElementById("canvas"),
    stage: document.getElementById("stage"),
    readyOverlay: document.getElementById("ready-overlay"),
    readyArchive: document.getElementById("ready-archive"),
    playControl: document.getElementById("play-control"),
    btnStartLabel: document.getElementById("btn-start-label"),
    playReason: document.getElementById("play-reason"),
    savesHint: document.getElementById("saves-hint"),
    storageStatus: document.getElementById("storage-status"),
    tabs: Array.from(document.querySelectorAll('.tabs [role="tab"]')),
    startFullscreen: document.getElementById("start-fullscreen"),
    repoLink: document.getElementById("repo-link"),
    stepDrop: document.getElementById("step-drop"),
    setupSlot: document.querySelector('[data-slot="setup"]'),
    readySlot: document.querySelector('[data-slot="ready"]'),
  };

  const PREF_FULLSCREEN = "smashset-forever.startFullscreen";

  let wasmModule = null;
  let gameRunning = false;
  let gameExited = false;
  let saveStorageReady = false;
  let saveBusy = false;
  let resetConfirmation = null;
  let transfer = null;
  let selectedZipName = "";
  let selectedZipBytes = null;
  let zipFromCache = false;
  let cachedSoundfontBytes = null;
  let soundfontPreparation = null;
  let soundfontState = "fallback";
  let telemetryTimer = null;
  let storageState = "unknown";
  let storageAsked = false;

  function setStorageState(next) {
    storageState = next;
    if (dom.storageStatus) {
      dom.storageStatus.textContent = STORAGE_TEXT[next] || "";
    }
  }

  async function refreshStorageStatus() {
    const manager = navigator.storage;
    if (!manager || typeof manager.persisted !== "function" || typeof manager.persist !== "function") {
      setStorageState("unsupported");
      return false;
    }
    try {
      const kept = await manager.persisted();
      setStorageState(kept ? "protected" : "not protected");
      return kept;
    } catch {
      setStorageState("unsupported");
      return false;
    }
  }

  // Call from a click: Firefox may show a permission prompt. Never throws, and asks at most once per visit.
  async function protectStorage() {
    if (await refreshStorageStatus() || storageState === "unsupported" || storageAsked) {
      return storageState === "protected";
    }
    storageAsked = true;
    try {
      const kept = await navigator.storage.persist();
      setStorageState(kept ? "protected" : "not protected");
    } catch (err) {
      appendLog(`[web] Could not ask for persistent storage: ${err}`);
    }
    return storageState === "protected";
  }

  // Engine status is shown only while loading or when something is wrong; "ready" stays quiet.
  function setStatus(text, tone = "neutral") {
    dom.statusPill.textContent = text;
    dom.statusPill.classList.toggle("hidden", tone === "ready");
    dom.statusPill.classList.toggle("is-error", tone === "error");
  }

  function setMidiPill(text) {
    if (!dom.midiPill) return;
    dom.midiPill.textContent = text;
  }

  function readFullscreenPref() {
    try {
      return window.localStorage.getItem(PREF_FULLSCREEN) === "1";
    } catch {
      return false;
    }
  }

  function writeFullscreenPref(enabled) {
    try {
      window.localStorage.setItem(PREF_FULLSCREEN, enabled ? "1" : "0");
    } catch {
      // Storage can be blocked (private mode); the checkbox still works for this visit.
    }
  }

  function formatSize(bytes) {
    const mb = bytes / (1024 * 1024);
    return mb >= 1 ? `${mb.toFixed(1)} MB` : `${Math.max(1, Math.round(bytes / 1024))} KB`;
  }

  function isPrivateBundle() {
    return wasmModule !== null && wasmModule._smashset_web_is_private_bundle() === 1;
  }

  // Picks which stage panel is visible: first-visit steps, returning "just play", running, or exited.
  function renderStage() {
    let state;
    if (gameExited) state = "exited";
    else if (gameRunning) state = "running";
    else if ((selectedZipBytes !== null && zipFromCache) || (isPrivateBundle() && selectedZipBytes === null))
      state = "ready";
    else state = "setup";

    dom.stage.dataset.state = state;
    dom.overlay.classList.toggle("hidden", state !== "setup");
    dom.readyOverlay.classList.toggle("hidden", state !== "ready");
    dom.exitOverlay.classList.toggle("hidden", state !== "exited");

    const slot = state === "ready" ? dom.readySlot : dom.setupSlot;
    if (dom.playControl.parentElement !== slot) slot.appendChild(dom.playControl);

    const hasZip = selectedZipBytes !== null;
    dom.stepDrop.classList.toggle("is-done", hasZip);
    dom.dropzone.classList.toggle("has-file", hasZip);
    dom.btnClearZip.classList.toggle("hidden", !(hasZip && zipFromCache));
    dom.savesHint.hidden = !gameRunning;
    if (state === "ready") {
      dom.readyArchive.textContent = hasZip
        ? `${selectedZipName} · ${formatSize(selectedZipBytes.byteLength)} · stored in this browser`
        : "Built-in private bundle";
    }
  }

  function isValidSf2Bytes(rawBytes) {
    const bytes = toUint8Array(rawBytes);
    if (!bytes || bytes.byteLength < 64) return false;
    return (
      bytes[0] === 0x52 &&
      bytes[1] === 0x49 &&
      bytes[2] === 0x46 &&
      bytes[3] === 0x46 &&
      bytes[8] === 0x73 &&
      bytes[9] === 0x66 &&
      bytes[10] === 0x62 &&
      bytes[11] === 0x6b
    );
  }

  function appendLog(line) {
    const clean = String(line ?? "");
    dom.consoleLog.textContent += clean + "\n";
    dom.consoleLog.scrollTop = dom.consoleLog.scrollHeight;
  }

  function showSaveNotice(text, isWarning = false) {
    if (dom.saveNotice) {
      dom.saveNotice.textContent = text;
      dom.saveNotice.classList.remove("hidden", "notice-ok", "notice-warn");
      dom.saveNotice.classList.add(isWarning ? "notice-warn" : "notice-ok");
    }
    appendLog(`[web] ${text}`);
  }

  function toUint8Array(data) {
    if (data instanceof Uint8Array) return data;
    if (data instanceof ArrayBuffer) return new Uint8Array(data);
    if (ArrayBuffer.isView(data)) {
      return new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
    }
    return null;
  }

  function validateSaveFile(filename, rawBytes) {
    const base = String(filename || "").split(/[\\/]/).pop() || "";
    const key = base.toLowerCase();
    const spec = Object.hasOwn(KNOWN_SAVE_FILES, key) ? KNOWN_SAVE_FILES[key] : null;
    if (!spec) {
      return {
        ok: false,
        reason: `Unsupported file "${base}" (allowed: ${KNOWN_SAVE_LIST})`,
      };
    }

    const bytes = toUint8Array(rawBytes);
    if (!bytes) {
      return { ok: false, reason: `Invalid file data for "${base}"` };
    }

    if (spec.exactBytes !== undefined && bytes.byteLength !== spec.exactBytes) {
      return {
        ok: false,
        reason: `"${base}" must be exactly ${spec.exactBytes} bytes (got ${bytes.byteLength})`,
      };
    }

    if (spec.isText) {
      if (bytes.byteLength < spec.minBytes || bytes.byteLength > spec.maxBytes) {
        return {
          ok: false,
          reason: `"${base}" size must be ${spec.minBytes}..${spec.maxBytes} bytes (got ${bytes.byteLength})`,
        };
      }
      if (bytes.includes(0)) {
        return {
          ok: false,
          reason: `"${base}" must be plain text without NUL bytes`,
        };
      }
    }

    return { ok: true, canonical: spec.canonical, bytes };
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

  async function loadCachedSoundfont() {
    try {
      const db = await openAssetDb();
      if (!db) return null;
      const entry = await new Promise((resolve) => {
        const tx = db.transaction(DB_STORE, "readonly");
        const req = tx.objectStore(DB_STORE).get(DB_SOUNDFONT_KEY);
        req.onsuccess = () => resolve(req.result || null);
        req.onerror = () => resolve(null);
      });
      const candidate = entry && entry.bytes ? toUint8Array(entry.bytes) : toUint8Array(entry);
      return isValidSf2Bytes(candidate) ? candidate : null;
    } catch {
      return null;
    }
  }

  async function saveCachedSoundfont(bytes) {
    try {
      const db = await openAssetDb();
      if (!db || !isValidSf2Bytes(bytes)) return;
      await new Promise((resolve) => {
        const tx = db.transaction(DB_STORE, "readwrite");
        tx.objectStore(DB_STORE).put({ name: "GeneralUser-GS.sf2", bytes }, DB_SOUNDFONT_KEY);
        tx.oncomplete = () => resolve();
        tx.onerror = () => resolve();
      });
    } catch {
      // Best-effort browser cache.
    }
  }

  function stageAndApplySoundfontToWasm(bytes) {
    if (!wasmModule || !gameRunning || gameExited || !isValidSf2Bytes(bytes)) {
      return false;
    }
    try {
      wasmModule.FS.mkdirTree("/tmp");
      wasmModule.FS.writeFile(SOUNDFONT_TMP_PATH, bytes);
      const rc = wasmModule.ccall(
        "smashset_web_load_soundfont_file",
        "number",
        ["string"],
        [SOUNDFONT_TMP_PATH]
      );
      if (rc === 1) {
        soundfontState = "loaded";
        cachedSoundfontBytes = null;
        setMidiPill("Music: Roland GS SoundFont");
        return true;
      }
    } catch (err) {
      appendLog(`[web] Failed to apply SoundFont into WASM: ${err}`);
    }
    return false;
  }

  async function fetchSoundfontWithProgress(url) {
    const resp = await fetch(url, { mode: "cors" });
    if (!resp.ok) {
      throw new Error(`HTTP ${resp.status}`);
    }
    const headerLen = Number(resp.headers.get("content-length") || "0");
    const totalBytes = headerLen > 0 ? headerLen : DEFAULT_SOUNDFONT_BYTES;

    if (!resp.body || typeof resp.body.getReader !== "function") {
      return new Uint8Array(await resp.arrayBuffer());
    }

    const reader = resp.body.getReader();
    const chunks = [];
    let received = 0;
    let lastPct = -1;
    while (true) {
      const { done, value } = await reader.read();
      if (done) break;
      if (value && value.byteLength > 0) {
        chunks.push(value);
        received += value.byteLength;
        const pct = Math.min(99, Math.floor((received * 100) / totalBytes));
        if (pct !== lastPct) {
          lastPct = pct;
          setMidiPill(`Music: downloading SoundFont ${pct}%`);
        }
      }
    }

    const out = new Uint8Array(received);
    let offset = 0;
    for (const chunk of chunks) {
      out.set(chunk, offset);
      offset += chunk.byteLength;
    }
    return out;
  }

  async function prepareSoundfontInBackground() {
    const cached = await loadCachedSoundfont();
    if (cached) {
      cachedSoundfontBytes = cached;
      soundfontState = "cached";
      setMidiPill("Music: Roland GS SoundFont (cached)");
      if (gameRunning && wasmModule && !gameExited) {
        stageAndApplySoundfontToWasm(cached);
      }
      return;
    }

    if (typeof navigator !== "undefined" && navigator.onLine === false) {
      soundfontState = "fallback";
      setMidiPill("Music: built-in synth");
      appendLog("[web] Browser offline; using built-in 64-voice synth.");
      return;
    }

    try {
      soundfontState = "fetching";
      setMidiPill("Music: downloading SoundFont 0%");
      const bytes = await fetchSoundfontWithProgress(DEFAULT_SOUNDFONT_URL);
      if (!isValidSf2Bytes(bytes)) {
        throw new Error("Invalid SoundFont header");
      }
      await saveCachedSoundfont(bytes);
      if (gameRunning && wasmModule && !gameExited) {
        stageAndApplySoundfontToWasm(bytes);
      } else if (!gameExited) {
        cachedSoundfontBytes = bytes;
        soundfontState = "ready";
        setMidiPill("Music: Roland GS SoundFont");
      }
    } catch {
      soundfontState = "fallback";
      setMidiPill("Music: built-in synth");
      appendLog("[web] Roland GS SoundFont fetch skipped/offline; using built-in 64-voice synth.");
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
      if (meta.version) dom.versionBadge.textContent = meta.version;
      if (meta.license) dom.licenseBadge.textContent = meta.license;

      const links = Array.isArray(meta.links) ? meta.links : [];
      const downloads = links.filter((l) => l.type === "download");
      const repo = links.find((l) => l.type === "repository");
      const others = links.filter((l) => l.type !== "download" && l.type !== "repository");
      if (repo && repo.url) dom.repoLink.href = repo.url;

      const makeLink = (link) => {
        const a = document.createElement("a");
        a.href = link.url;
        a.target = "_blank";
        a.rel = "noopener noreferrer";
        return a;
      };

      dom.downloadLinksList.replaceChildren();
      for (const link of downloads) {
        const li = document.createElement("li");
        const a = makeLink(link);
        a.className = "download-link";
        a.innerHTML = '<svg class="icon" aria-hidden="true"><use href="#i-download" /></svg>';
        const label = document.createElement("span");
        label.textContent = link.name;
        if (link.note) {
          const note = document.createElement("small");
          note.textContent = link.note;
          label.appendChild(note);
        }
        a.appendChild(label);
        li.appendChild(a);
        dom.downloadLinksList.appendChild(li);
      }
      if (downloads.length === 0) {
        const li = document.createElement("li");
        li.className = "muted";
        li.textContent = "No download link is configured for this build.";
        dom.downloadLinksList.appendChild(li);
      }

      dom.projectLinksList.replaceChildren();
      for (const link of others) {
        const a = makeLink(link);
        a.textContent = link.name;
        if (link.note) a.title = link.note;
        dom.projectLinksList.appendChild(a);
      }
    } catch (err) {
      appendLog(`[web] Failed to load project_info.json: ${err}`);
    }
  }

  function refreshLaunchButtons() {
    const ready = wasmModule !== null && saveStorageReady && !gameRunning && !saveBusy;
    const isPrivate = isPrivateBundle();
    dom.btnStart.disabled = !ready || gameExited || (!isPrivate && selectedZipBytes === null);
    dom.btnStartLabel.textContent =
      wasmModule === null ? "Loading…" : isPrivate && selectedZipBytes === null ? "Play private bundle" : "Play";
    dom.btnStartDiagnostic.disabled = !ready || gameExited;
    for (const button of [dom.btnExportSaves, dom.btnImportSaves, dom.btnSendSave,
                          dom.btnReceiveSave, dom.btnResetSave]) {
      button.disabled = !ready;
    }
    dom.btnCancelTransfer.hidden = !transfer;
    dom.micMonitor.hidden = !transfer?.listen;
    dom.playReason.textContent = !dom.btnStart.disabled
      ? ""
      : wasmModule === null
        ? "Loading the game engine…"
        : selectedZipBytes === null && !isPrivate
          ? "Drop the zip in step 2 first."
          : "";
    renderStage();
  }

  async function acceptZipFile(file) {
    if (!file) return;
    if (!/\.zip$/i.test(file.name)) {
      dom.zipStatus.textContent = `"${file.name}" is not a .zip file. Drop the SmashSet zip you downloaded.`;
      return;
    }
    let bytes;
    try {
      bytes = new Uint8Array(await file.arrayBuffer());
    } catch (err) {
      dom.zipStatus.textContent = `Could not read "${file.name}". Try choosing it again.`;
      appendLog(`[web] Failed to read ZIP: ${err}`);
      return;
    }
    selectedZipName = file.name;
    selectedZipBytes = bytes;
    zipFromCache = false;
    const sizeText = formatSize(bytes.byteLength);
    dom.zipStatus.textContent = `${file.name} · ${sizeText} · ready`;
    if (dom.zipSize) dom.zipSize.textContent = sizeText;
    if (dom.rememberZip.checked) {
      await saveCachedZip(file.name, bytes);
    }
    refreshLaunchButtons();
    if (!dom.btnStart.disabled) dom.btnStart.focus();
  }

  function startRuntime(useZipBytes) {
    if (!wasmModule || !saveStorageReady || gameRunning || gameExited || saveBusy) return;
    gameExited = false;
    gameRunning = true;
    renderStage();
    dom.btnFullscreen.disabled = false;
    dom.btnCloseGame.disabled = false;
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

    if (cachedSoundfontBytes && isValidSf2Bytes(cachedSoundfontBytes)) {
      try {
        wasmModule.FS.mkdirTree("/tmp");
        wasmModule.FS.writeFile(SOUNDFONT_TMP_PATH, cachedSoundfontBytes);
        argv.push("--soundfont", SOUNDFONT_TMP_PATH);
      } catch (err) {
        appendLog(`[web] Failed staging SoundFont in MEMFS: ${err}`);
      }
    }

    setStatus("Playing", "ready");
    dom.canvas.focus();
    try {
      wasmModule.callMain(argv);
    } catch (err) {
      appendLog(`[web] callMain exception: ${err}`);
      setStatus("The game stopped with an error. See the runtime log below.", "error");
      void handleRuntimeExit();
    } finally {
      if (wasmModule._smashset_web_has_soundfont() === 1) {
        soundfontState = "loaded";
        cachedSoundfontBytes = null;
        setMidiPill("Music: Roland GS SoundFont");
      }
    }

    if (telemetryTimer !== null) clearInterval(telemetryTimer);
    telemetryTimer = setInterval(() => {
      if (!wasmModule || !gameRunning) return;
      const ticks = wasmModule._smashset_web_get_tick_count();
      dom.tickCounter.textContent = `tick ${ticks}`;
    }, 250);
    if (!soundfontPreparation && soundfontState !== "loaded") {
      soundfontPreparation = prepareSoundfontInBackground().finally(() => {
        soundfontPreparation = null;
      });
    }
  }

  async function handleRuntimeExit() {
    if (!gameRunning || dom.btnCloseGame.dataset.closing === "sync") return;
    dom.btnCloseGame.dataset.closing = "sync";
    dom.btnCloseGame.disabled = true;
    if (telemetryTimer !== null) {
      clearInterval(telemetryTimer);
      telemetryTimer = null;
    }
    if (document.fullscreenElement) {
      document.exitFullscreen().catch(() => {});
    }
    dom.btnFullscreen.disabled = true;
    const finished = wasmModule;
    let saved = false;
    try {
      await syncSaves(false, finished);
      saved = true;
    } catch (error) {
      showSaveNotice("Could not save the closed game: " + error, true);
      // Retain the in-memory files so the player can still export a backup.
    }
    if (saved) {
      try {
        const next = await createRuntime(finished);
        wasmModule = next;
        setStatus(next.saveVolatile ? "Game closed. Export a ZIP to keep this save." :
          "Game closed, progress saved");
      } catch (error) {
        showSaveNotice("Game closed and saved. Reload the page to play again.", true);
      }
    }
    gameRunning = false;
    if (soundfontState === "loaded") soundfontState = "fallback";
    gameExited = wasmModule === finished;
    delete dom.btnCloseGame.dataset.closing;
    refreshSaveSummary();
    refreshLaunchButtons();
    (dom.btnStart.disabled || gameExited ? dom.btnSendSave : dom.btnStart).focus();
  }

  function syncSaves(populate, module = wasmModule) {
    return new Promise((resolve, reject) => {
      module.FS.syncfs(populate, (error) => error ? reject(error) : resolve());
    });
  }

  async function createRuntime(previous) {
    const module = await window.createSmashSetModule({
      canvas: dom.canvas,
      noInitialRun: true,
      locateFile: (path) => "./" + path,
      print: (txt) => appendLog(txt),
      printErr: (txt) => appendLog("[err] " + txt),
    });
    if (previous?.saveVolatile) {
      module.saveVolatile = true;
      if (previous.FS.analyzePath(SAVE_DIR).exists) {
        module.FS.mkdirTree(SAVE_DIR);
        for (const name of previous.FS.readdir(SAVE_DIR)) {
          if (Object.hasOwn(KNOWN_SAVE_FILES, name.toLowerCase())) {
            module.FS.writeFile(SAVE_DIR + "/" + name, previous.FS.readFile(SAVE_DIR + "/" + name));
          }
        }
      }
      return module;
    }
    module._smashset_web_mount_save_volume();
    try {
      await syncSaves(true, module);
    } catch (error) {
      module.FS.unmount(SAVE_MOUNT);
      module.saveVolatile = true;
      showSaveNotice("Browser storage is unavailable. Export a ZIP to keep your save after closing this page.", true);
      appendLog("[web] Could not read IndexedDB: " + error);
    }
    return module;
  }

  function writeList(element, entries) {
    element.replaceChildren(...entries.map((entry) => {
      const item = document.createElement("li");
      item.textContent = entry;
      return item;
    }));
  }

  function refreshSaveSummary() {
    if (!wasmModule || !saveStorageReady) return;
    const summary = wasmModule.ccall("smashset_web_save_summary", "string", [], []);
    const [modes, items] = summary.trim().split("\n\n");
    writeList(dom.saveModes, modes ? modes.split("\n") : ["Unavailable"]);
    writeList(dom.saveItems, items ? items.split("\n") : ["None yet"]);
  }

  function canManageSaves() {
    return wasmModule && saveStorageReady && !gameRunning && !saveBusy;
  }

  function askToResetSavegame() {
    if (!canManageSaves()) return;
    saveBusy = true;
    dom.saveNotice.classList.add("hidden");
    dom.btnResetSave.hidden = true;
    dom.saveResetConfirm.hidden = false;
    dom.btnConfirmReset.disabled = true;
    const deadline = performance.now() + 15000;
    const updateCountdown = () => {
      const seconds = Math.ceil((deadline - performance.now()) / 1000);
      dom.saveResetCountdown.textContent = seconds > 0 ?
        `Confirm in ${seconds}s. Select Cancel to go back.` : "Select Confirm reset to continue, or Cancel.";
      if (seconds <= 0) {
        clearInterval(resetConfirmation.timer);
        dom.btnConfirmReset.disabled = false;
      }
    };
    resetConfirmation = {deadline, timer: setInterval(updateCountdown, 250)};
    updateCountdown();
    refreshLaunchButtons();
    dom.btnCancelReset.focus();
  }

  async function finishResetSavegame(confirmed) {
    if (!resetConfirmation || (confirmed && performance.now() < resetConfirmation.deadline)) return;
    clearInterval(resetConfirmation.timer);
    resetConfirmation = null;
    dom.saveResetConfirm.hidden = true;
    try {
      if (confirmed) {
        const error = wasmModule.ccall("smashset_web_reset_savegame", "string", [], []);
        if (error) throw new Error(error);
        refreshSaveSummary();
        await syncSaves(false);
        showSaveNotice(wasmModule.saveVolatile ? "Savegame reset for this visit." : "Savegame reset.");
      }
    } catch (error) {
      showSaveNotice("Could not save the reset: " + error.message, true);
    } finally {
      saveBusy = false;
      dom.btnResetSave.hidden = false;
      refreshLaunchButtons();
      dom.btnResetSave.focus();
    }
  }

  function closeAudioContext(context) {
    if (context.state !== "closed") void context.close().catch(() => {});
  }

  function stopTransfer(current, closeContext = true) {
    clearTimeout(current.timer);
    if (current.playing) {
      current.source.stop();
      current.playing = false;
    }
    current.source?.disconnect();
    current.processor?.disconnect();
    current.microphone?.getTracks().forEach((track) => track.stop());
    if (closeContext) closeAudioContext(current.context);
  }

  function updateMicMonitor(current, pcm) {
    let energy = 0;
    for (const sample of pcm) {
      energy += sample * sample;
    }
    const db = Math.round(10 * Math.log10(Math.min(1, Math.max(1e-6, energy / pcm.length))));
    current.heardInput ||= db > -60;
    current.receivedSamples = true;
    dom.micLevel.value = db + 60;
    dom.micReading.textContent = db > -60 ? db + " dBFS" : "Below −60 dBFS";
  }

  function submitMicrophonePcm(current, pcm) {
    const offset = wasmModule._smashset_web_save_microphone() / 4;
    const heap = wasmModule.HEAPF32;
    let count = pcm.length;
    if (current.context.sampleRate === MODEM_SAMPLE_RATE) {
      heap.set(pcm, offset);
    } else {
      const step = current.context.sampleRate / MODEM_SAMPLE_RATE;
      let position = current.samplePosition ?? 0;
      count = 0;
      while (position < pcm.length - 1) {
        const index = Math.floor(position);
        const left = index >= 0 ? pcm[index] : current.lastSample;
        heap[offset + count++] = left + (pcm[index + 1] - left) * (position - index);
        position += step;
      }
      current.samplePosition = position - pcm.length;
      current.lastSample = pcm.at(-1);
    }
    return wasmModule._smashset_web_submit_save_samples(count);
  }

  function finishTransfer(current, notice, warning = false) {
    const wasSending = current.playing;
    stopTransfer(current);
    if (transfer !== current) return;
    transfer = null;
    saveBusy = false;
    wasmModule._smashset_web_cancel_save_receiver();
    refreshLaunchButtons();
    if (notice) {
      showSaveNotice(wasSending ? notice + " Remember to lower the media volume." : notice, warning);
    }
  }

  async function confirmOverwrite(changes) {
    writeList(dom.saveChanges, changes);
    dom.saveConfirm.returnValue = "cancel";
    const choice = new Promise((resolve) => dom.saveConfirm.addEventListener("close", resolve, {once: true}));
    dom.saveConfirm.showModal();
    await choice;
    return dom.saveConfirm.returnValue === "overwrite";
  }

  async function playSaveCue(context, success) {
    try {
      if (selectedZipBytes) {
        const fs = wasmModule.FS;
        const archive = "/tmp/memory-card-assets.zip";
        const cue = "/tmp/memory-card-cue.wav";
        fs.mkdirTree("/tmp");
        fs.writeFile(archive, selectedZipBytes);
        let bytes;
        try {
          const path = wasmModule.ccall("smashset_web_save_cue_path", "string", ["number"], [success]);
          if (wasmModule.ccall("smashset_web_extract_save_file", "number",
              ["string", "string", "string", "number"], [archive, path, cue, 1024 * 1024]) === 1) {
            bytes = fs.readFile(cue);
            fs.unlink(cue);
          }
        } finally {
          fs.unlink(archive);
        }
        if (bytes) {
          try {
            const source = context.createBufferSource();
            source.buffer = await context.decodeAudioData(bytes.buffer);
            source.connect(context.destination);
            source.onended = () => closeAudioContext(context);
            source.start();
            return;
          } catch (error) {
            appendLog("[web] Could not play the archive's save cue: " + error);
          }
        }
      }
      const tone = context.createOscillator();
      const volume = context.createGain();
      tone.frequency.value = success ? 620 : 260;
      volume.gain.setValueAtTime(0.08, context.currentTime);
      volume.gain.exponentialRampToValueAtTime(0.001, context.currentTime + 0.14);
      tone.connect(volume).connect(context.destination);
      tone.onended = () => closeAudioContext(context);
      tone.start();
      tone.stop(context.currentTime + 0.14);
    } catch {
      closeAudioContext(context);
    }
  }

  async function confirmAudioSave(current) {
    stopTransfer(current, false);
    transfer = null;
    refreshLaunchButtons();
    const changes = wasmModule.ccall("smashset_web_save_changes", "string", [], []).trim();
    let cue;
    try {
      if (!await confirmOverwrite(changes ? changes.split("\n") : ["No changes to unlocks, records or items."])) {
        showSaveNotice("Transfer canceled.");
        return;
      }
      const error = wasmModule.ccall("smashset_web_apply_memory_card", "string", [], []);
      if (error) throw new Error(error);
      await syncSaves(false);
      void protectStorage();
      refreshSaveSummary();
      showSaveNotice(wasmModule.saveVolatile ? "Memory Card loaded for this visit. Export a ZIP to keep it." :
        "Memory Card saved.");
      cue = true;
    } catch (error) {
      showSaveNotice("Could not save the Memory Card: " + error.message, true);
      cue = false;
    } finally {
      wasmModule._smashset_web_cancel_save_receiver();
      saveBusy = false;
      refreshLaunchButtons();
      dom.btnReceiveSave.focus();
      if (cue === undefined) closeAudioContext(current.context);
      else void playSaveCue(current.context, cue);
    }
  }

  async function startAudioTransfer(listen) {
    if (!canManageSaves()) return;
    let current;
    try {
      current = {context: new AudioContext(), listen};
      transfer = current;
      dom.micLevel.value = 0;
      dom.micReading.textContent = "Waiting for audio samples";
      dom.micLock.textContent = "";
      saveBusy = true;
      refreshLaunchButtons();
      await current.context.resume();
      if (transfer !== current) return;
      if (!listen) {
        const size = wasmModule._smashset_web_prepare_save_audio();
        if (!size) throw new Error("The save could not be read.");
        const offset = wasmModule._smashset_web_save_audio_samples() / 4;
        const buffer = current.context.createBuffer(1, size, MODEM_SAMPLE_RATE);
        buffer.copyToChannel(wasmModule.HEAPF32.subarray(offset, offset + size), 0);
        current.source = current.context.createBufferSource();
        current.source.buffer = buffer;
        current.source.loop = true;
        current.source.connect(current.context.destination);
        showSaveNotice([
          "Repeating Memory Card signal.", "",
          "Near-ultrasonic signal. You may not hear it.",
          "Set media volume to maximum. Lower it if it crackles.",
          "Bring the speaker close to the receiving microphone.", "",
          "Select Cancel transfer to stop sending.",
        ].join("\n"));
        current.source.start();
        current.playing = true;
        return;
      }
      if (!navigator.mediaDevices?.getUserMedia) {
        throw new Error("Microphone access requires a secure browser page.");
      }
      showSaveNotice("Waiting for microphone access…");
      const audio = {channelCount: 1, echoCancellation: false, noiseSuppression: false, autoGainControl: false};
      current.microphone = await navigator.mediaDevices.getUserMedia({audio});
      if (transfer !== current) {
        stopTransfer(current);
        return;
      }
      wasmModule._smashset_web_start_save_receiver();
      current.source = current.context.createMediaStreamSource(current.microphone);
      current.processor = current.context.createScriptProcessor(2048, 1, 1);
      current.processor.onaudioprocess = (event) => {
        if (transfer !== current) return;
        const pcm = event.inputBuffer.getChannelData(0);
        updateMicMonitor(current, pcm);
        if (submitMicrophonePcm(current, pcm)) {
          void confirmAudioSave(current);
        } else {
          const status = wasmModule._smashset_web_save_signal_locked()
            ? "Signal locked. Receiving data..." : "Searching for signal...";
          if (dom.micLock.textContent !== status) dom.micLock.textContent = status;
        }
      };
      current.source.connect(current.processor).connect(current.context.destination);
      current.timer = setTimeout(() => {
        const message = !current.receivedSamples ? "No microphone samples. Check input and permissions."
          : !current.heardInput ? "Microphone is silent. Check mute and the selected input."
          : "Sound detected, but no valid Memory Card signal. Move the devices closer and retry.";
        finishTransfer(current, message, true);
      }, 45000);
      showSaveNotice("Listening. Choose Send on the other device.");
    } catch (error) {
      if (current && transfer !== current) return;
      const micErrors = {
        NotFoundError: "No microphone detected by the browser.",
        NotAllowedError: "Microphone access denied. Allow it in the site's permissions and retry.",
        NotReadableError: "Could not open the microphone. Check the system input device and try again.",
      };
      const notice = (listen && micErrors[error.name]) || ("Audio transfer unavailable: " + error.message);
      if (current) finishTransfer(current, notice, true);
      else showSaveNotice(notice, true);
    }
  }

  function updateGamepadPill() {
    const pads = navigator.getGamepads ? Array.from(navigator.getGamepads()).filter(Boolean) : [];
    dom.gamepadPill.textContent =
      pads.length === 0 ? "No gamepad" : pads.length === 1 ? "1 gamepad connected" : `${pads.length} gamepads connected`;
  }

  // Saves section tabs (WAI-ARIA tabs pattern: click, Left/Right/Home/End, automatic activation).
  function selectTab(tab, focus = false) {
    if (resetConfirmation && tab.id !== "tab-reset") {
      void finishResetSavegame(false);
      focus = true;
    }
    for (const t of dom.tabs) {
      const selected = t === tab;
      t.setAttribute("aria-selected", selected ? "true" : "false");
      t.tabIndex = selected ? 0 : -1;
      const panel = document.getElementById(t.getAttribute("aria-controls"));
      if (panel) panel.hidden = !selected;
    }
    if (focus) tab.focus();
  }

  function bindTabs() {
    dom.tabs.forEach((tab, i) => {
      tab.addEventListener("click", () => selectTab(tab));
      tab.addEventListener("keydown", (ev) => {
        const last = dom.tabs.length - 1;
        let next = null;
        if (ev.key === "ArrowRight") next = i === last ? 0 : i + 1;
        else if (ev.key === "ArrowLeft") next = i === 0 ? last : i - 1;
        else if (ev.key === "Home") next = 0;
        else if (ev.key === "End") next = last;
        if (next !== null) {
          ev.preventDefault();
          selectTab(dom.tabs[next], true);
        }
      });
    });
  }

  function bindTouchPad() {
    const pressed = new Map();
    const update = () => {
      if (!wasmModule || !gameRunning || gameExited) return;
      let mask = 0;
      for (const bit of pressed.values()) mask |= bit;
      wasmModule._smashset_web_set_touch_pad(mask);
    };
    for (const button of document.querySelectorAll("[data-touch-pad]")) {
      button.addEventListener("pointerdown", (event) => {
        if (event.button !== 0) return;
        event.preventDefault();
        button.setPointerCapture(event.pointerId);
        pressed.set(event.pointerId, Number(button.dataset.touchPad));
        update();
      });
      const release = (event) => {
        if (pressed.delete(event.pointerId)) update();
      };
      for (const event of ["pointerup", "pointercancel", "lostpointercapture"]) {
        button.addEventListener(event, release);
      }
    }
    window.addEventListener("blur", () => {
      pressed.clear();
      update();
    });
  }

  function bindUiEvents() {
    bindTouchPad();
    bindTabs();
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

    dom.rememberZip.addEventListener("change", () => {
      if (!selectedZipBytes || zipFromCache) return;
      if (dom.rememberZip.checked) {
        void saveCachedZip(selectedZipName, selectedZipBytes);
      } else {
        void clearCachedZip();
      }
    });

    dom.btnClearZip.addEventListener("click", async () => {
      await clearCachedZip();
      selectedZipName = "";
      selectedZipBytes = null;
      zipFromCache = false;
      dom.zipInput.value = "";
      dom.zipStatus.textContent = "Removed from this browser. Your saves are kept.";
      refreshLaunchButtons();
      dom.dropzone.focus();
    });

    dom.startFullscreen.checked = readFullscreenPref();
    dom.startFullscreen.addEventListener("change", () => {
      writeFullscreenPref(dom.startFullscreen.checked);
    });

    dom.btnStart.addEventListener("click", () => {
      // Not awaited: the game starts whatever the browser answers.
      void protectStorage();
      // Must run inside the click: browsers only grant full screen during a user gesture.
      if (dom.startFullscreen.checked && dom.stage.requestFullscreen) {
        dom.stage.requestFullscreen().catch(() => {});
      }
      startRuntime(selectedZipBytes !== null || !isPrivateBundle());
    });
    dom.btnStartDiagnostic.addEventListener("click", () => startRuntime(false));

    dom.btnFullscreen.addEventListener("click", () => {
      if (document.fullscreenElement) {
        document.exitFullscreen().catch(() => {});
      } else {
        // Fullscreen the canvas container (not the bare canvas) so CSS sizes the stage to the whole screen and
        // SDL letterboxes the 640x480 image inside it.
        const stage = dom.stage || dom.canvas;
        if (stage.requestFullscreen) {
          stage
            .requestFullscreen()
            .then(() => dom.canvas.focus({ preventScroll: true }))
            .catch(() => {});
        }
      }
    });

    // Browsers (notably Firefox) may fire the viewport resize before the fullscreen layout settles, so SDL can
    // size its drawing buffer from stale dimensions and show a cropped/zoomed frame. Re-announce the final
    // size once layout is stable so SDL recomputes the canvas and letterbox.
    function nudgeSdlResize() {
      requestAnimationFrame(() => requestAnimationFrame(() => window.dispatchEvent(new Event("resize"))));
      setTimeout(() => window.dispatchEvent(new Event("resize")), 250);
    }

    // While fullscreen (shell button or in-game OPTION -> Full Screen), reserve ESC for the game via the
    // Keyboard Lock API: a short ESC press reaches the game, holding ESC exits fullscreen (the browser shows
    // its own "press and hold Esc" hint). Supported in Chromium browsers; elsewhere this is a no-op.
    // Browsers without Keyboard Lock (Firefox, Safari) cannot pass ESC to the game while fullscreen: say so.
    const canLockEscape = !!(navigator.keyboard && typeof navigator.keyboard.lock === "function");
    if (!canLockEscape && dom.fullscreenNote) {
      dom.fullscreenNote.classList.remove("hidden");
    }

    document.addEventListener("fullscreenchange", () => {
      nudgeSdlResize();
      // Clicking the toolbar button moves keyboard focus to it; hand it back to the game canvas
      // (SDL listens for keys on #canvas) so no extra click is needed after entering/leaving fullscreen.
      if (gameRunning) dom.canvas.focus({ preventScroll: true });
      const kb = navigator.keyboard;
      if (!kb || typeof kb.lock !== "function") return;
      if (document.fullscreenElement) {
        kb.lock(["Escape"]).catch(() => {});
      } else {
        kb.unlock();
      }
    });

    dom.btnExportSaves.addEventListener("click", () => {
      if (!canManageSaves()) return;
      try {
        if (!wasmModule.FS.analyzePath(SAVE_DIR).exists) {
          showSaveNotice("No save files yet. Play or receive a Memory Card first.", true);
          return;
        }
        const entries = wasmModule.FS.readdir(SAVE_DIR);
        const packed = [];
        for (const [lower, spec] of Object.entries(KNOWN_SAVE_FILES)) {
          const name = entries.includes(spec.canonical) ? spec.canonical :
            entries.find((entry) => entry.toLowerCase() === lower);
          if (!name) continue;
          const full = `${SAVE_DIR}/${name}`;
          const stat = wasmModule.FS.stat(full);
          if (wasmModule.FS.isFile(stat.mode)) {
            packed.push({ name: `Save/${spec.canonical}`, bytes: wasmModule.FS.readFile(full) });
          }
        }
        if (packed.length === 0) {
          showSaveNotice(`No recognized save files exist in browser storage yet (${KNOWN_SAVE_LIST}).`, true);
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
        showSaveNotice(`Exported ${packed.length} save file(s) to smashset-forever-saves.zip.`);
      } catch (err) {
        showSaveNotice(`Save export failed: ${err}`, true);
      }
    });

    dom.btnCloseGame.addEventListener("click", () => {
      if (!gameRunning) return;
      dom.btnCloseGame.disabled = true;
      wasmModule._smashset_web_close_game();
    });
    dom.btnReceiveSave.addEventListener("click", () => void startAudioTransfer(true));
    dom.btnSendSave.addEventListener("click", () => void startAudioTransfer(false));
    dom.btnResetSave.addEventListener("click", askToResetSavegame);
    dom.btnCancelReset.addEventListener("click", () => void finishResetSavegame(false));
    dom.btnConfirmReset.addEventListener("click", () => void finishResetSavegame(true));
    dom.btnCancelTransfer.addEventListener("click", () => {
      if (transfer) finishTransfer(transfer, transfer.playing ? "Sending stopped." : "Transfer canceled.");
    });
    dom.btnImportSaves.addEventListener("click", () => {
      if (canManageSaves()) dom.importSavesInput.click();
    });
    dom.importSavesInput.addEventListener("change", async () => {
      if (!canManageSaves() || !dom.importSavesInput.files?.length) return;
      saveBusy = true;
      refreshLaunchButtons();
      try {
        const accepted = [];
        const rejected = [];
        for (const file of dom.importSavesInput.files) {
          if (file.size > 1024 * 1024) {
            rejected.push(file.name + " is too large for a save backup.");
            continue;
          }
          const bytes = new Uint8Array(await file.arrayBuffer());
          if (/\.zip$/i.test(file.name)) {
            accepted.push(...extractZipSaves(file.name, bytes, rejected));
            continue;
          }
          const check = validateSaveFile(file.name, bytes);
          if (check.ok) {
            accepted.push(check);
          } else {
            rejected.push(check.reason);
          }
        }

        if (accepted.length === 0) {
          showSaveNotice(`Import rejected: ${rejected.join("; ")}`, true);
          return;
        }

        const fs = wasmModule.FS;
        const files = [...new Map(accepted.map((item) => [item.canonical, item])).values()];
        const existing = fs.analyzePath(SAVE_DIR).exists ? fs.readdir(SAVE_DIR) : [];
        const replacements = files.filter((item) => existing.some(
          (name) => name.toLowerCase() === item.canonical.toLowerCase()));
        if (replacements.length && !await confirmOverwrite(
            replacements.map((item) => "Replace " + item.canonical))) {
          showSaveNotice("Import canceled.");
          return;
        }
        fs.mkdirTree(SAVE_DIR);
        for (const item of files) {
          fs.writeFile(`${SAVE_DIR}/${item.canonical}`, item.bytes);
          for (const name of existing) {
            if (name !== item.canonical && name.toLowerCase() === item.canonical.toLowerCase()) {
              fs.unlink(`${SAVE_DIR}/${name}`);
            }
          }
        }

        const importedNames = files.map((item) => item.canonical).join(", ");
        const skipNote = rejected.length > 0 ? ` Skipped: ${rejected.join("; ")}.` : "";
        await syncSaves(false);
        void protectStorage();
        refreshSaveSummary();
        showSaveNotice(`Imported ${importedNames}. Ready to play.${skipNote}`, rejected.length > 0);
      } catch (err) {
        showSaveNotice(`Save import failed: ${err}`, true);
      } finally {
        dom.importSavesInput.value = "";
        saveBusy = false;
        refreshLaunchButtons();
      }
    });

    if (dom.btnReload) {
      dom.btnReload.addEventListener("click", () => window.location.reload());
    }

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

  function extractZipSaves(name, bytes, rejected) {
    const fs = wasmModule.FS;
    const archive = "/tmp/memory-card-import.zip";
    const output = "/tmp/memory-card-import.bin";
    const accepted = [];
    fs.mkdirTree("/tmp");
    fs.writeFile(archive, bytes);
    try {
      for (const spec of Object.values(KNOWN_SAVE_FILES)) {
        const result = wasmModule.ccall("smashset_web_extract_save_file", "number",
            ["string", "string", "string", "number"],
            [archive, "Save/" + spec.canonical, output, spec.exactBytes || spec.maxBytes]);
        if (result < 0) throw new Error(name + " contains an invalid save ZIP.");
        if (result > 0) {
          const check = validateSaveFile(spec.canonical, fs.readFile(output));
          if (check.ok) accepted.push(check);
          else rejected.push(check.reason);
          fs.unlink(output);
        }
      }
      return accepted;
    } finally {
      fs.unlink(archive);
    }
  }

  async function init() {
    bindUiEvents();
    void refreshStorageStatus();
    document.getElementById("audio-probe-link").hidden = Boolean(window.SMASHSET_PROJECT_INFO);
    const mobile = window.matchMedia("(max-width: 640px)");
    const stageArea = dom.stage.closest("section");
    const orderPanels = () => {
      if (mobile.matches) stageArea.before(dom.saves);
      else stageArea.after(dom.saves);
    };
    mobile.addEventListener("change", orderPanels);
    orderPanels();
    if (!window.SMASHSET_PROJECT_INFO && navigator.serviceWorker) {
      void navigator.serviceWorker.register("./service-worker.js").catch((error) => {
        appendLog("[web] Offline cache unavailable: " + error);
      });
    }
    await loadProjectMetadata();

    const cached = await loadCachedZip();
    if (cached && cached.bytes instanceof Uint8Array) {
      selectedZipName = cached.name || "SmashSet.zip";
      selectedZipBytes = cached.bytes;
      zipFromCache = true;
      dom.zipStatus.textContent = `${selectedZipName} · ${formatSize(cached.bytes.byteLength)} · stored in this browser`;
    }
    refreshLaunchButtons();

    if (typeof window.createSmashSetModule !== "function") {
      setStatus("The game engine files are missing from this site.", "error");
      appendLog("[web] smashset.js module loader not found.");
      return;
    }

    try {
      wasmModule = await createRuntime();
      saveStorageReady = true;

      const isPrivate = isPrivateBundle();
      dom.privateBadge.classList.toggle("hidden", !isPrivate);
      setStatus("Engine ready", "ready");
      refreshSaveSummary();
      refreshLaunchButtons();
    } catch (err) {
      setStatus("The game engine failed to load. Try reloading the page.", "error");
      appendLog(`[web] Failed to initialize WASM module: ${err}`);
    }
  }

  window.SmashSetWeb = {
    getModule: () => wasmModule,
    isRunning: () => gameRunning,
    hasExited: () => gameExited,
    onRuntimeReady: (hasSoundfont) => {
      if (hasSoundfont) {
        soundfontState = "loaded";
        cachedSoundfontBytes = null;
        setMidiPill("Music: Roland GS SoundFont");
      }
    },
    onExit: () => handleRuntimeExit(),
    validateSaveFile: (name, bytes) => validateSaveFile(name, bytes),
    getStatus: () => ({
      running: gameRunning,
      exited: gameExited,
      zipName: selectedZipName,
      soundfontLoaded: wasmModule ? wasmModule._smashset_web_has_soundfont() === 1 : false,
      soundfontState,
      storageState,
      tickCount: wasmModule ? wasmModule._smashset_web_get_tick_count() : 0,
      frameHashHex: wasmModule
        ? "0x" +
          BigInt.asUintN(64, BigInt(wasmModule._smashset_web_get_frame_hash()))
            .toString(16)
            .padStart(16, "0")
        : "0x0000000000000000",
    }),
    loadSoundfontBytes: (rawBytes) => {
      const bytes = toUint8Array(rawBytes);
      if (!isValidSf2Bytes(bytes)) return false;
      if (gameRunning && wasmModule && !gameExited) {
        return stageAndApplySoundfontToWasm(bytes);
      }
      cachedSoundfontBytes = bytes;
      soundfontState = "ready";
      setMidiPill("Music: Roland GS SoundFont");
      return true;
    },
    startDiagnostic: () => startRuntime(false),
    startWithZipBytes: (name, bytes) => {
      selectedZipName = name;
      selectedZipBytes = bytes;
      startRuntime(true);
    },
  };

  init();
})();
