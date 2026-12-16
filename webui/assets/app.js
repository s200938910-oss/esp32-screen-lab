/* ESP32 Screen Lab — Flasher WebUI
 * Pure static front-end: reads ./packages.json and renders flash cards
 * backed by ESP Web Tools (WebSerial).
 */

const REPO_URL = "https://github.com/s200938910-oss/esp32-screen-lab";

/* Pinned ESP Web Tools bundle; first reachable CDN wins. */
const ESP_WEB_TOOLS_VERSION = "10.5.2";
const ESP_WEB_TOOLS_SOURCES = [
  `https://unpkg.com/esp-web-tools@${ESP_WEB_TOOLS_VERSION}/dist/web/install-button.js?module`,
  `https://cdn.jsdelivr.net/npm/esp-web-tools@${ESP_WEB_TOOLS_VERSION}/+esm`,
];

const I18N = {
  zh: {
    docTitle: "ESP32 屏幕烧录中心 · ESP32 Screen Lab",
    brandSub: "屏幕烧录中心",
    navDocs: "接入指南",
    eyebrow: "ESP32 SCREEN LAB · WEB FLASHER",
    heroTitle: "ESP32 屏幕烧录中心",
    heroLead:
      "一套 WebUI，集中管理和烧录所有围绕 ESP32 屏幕的小程序。选择固件包，插上数据线，在浏览器里一键完成烧录 —— 无需安装任何软件。",
    serialChecking: "检测浏览器…",
    serialOk: "WebSerial 可用 · 可直接烧录",
    serialNo: "当前浏览器不支持 WebSerial",
    pkgCount: (n) => `${n} 个烧录包`,
    bannerTitle: "当前浏览器不支持 WebSerial",
    bannerDesc:
      "请使用桌面版 Chrome 或 Edge（89+）打开本页面进行烧录；你仍然可以下载下方固件文件手动烧录。",
    sectionTitle: "固件包",
    sectionSub: "每个小烧录包都是独立的分项目，可在下方直接烧录或下载。",
    searchPlaceholder: "搜索名称、描述或标签…",
    chipAll: "全部",
    install: "安装固件",
    slotsUnsupported: "此浏览器无法烧录",
    slotsNotAllowed: "请通过 HTTPS 访问",
    espLoadFailed: "烧录组件加载失败，请检查网络后刷新",
    docsLink: "说明文档 ↗",
    sourceLink: "源码 ↗",
    filesSummary: (count, size) => `固件文件 · ${count} 个 · ${size}`,
    updated: (date) => `更新于 ${date}`,
    download: "下载",
    downloadTitle: "下载该固件文件",
    emptyTitle: "还没有烧录包",
    emptyDesc: "第一个固件包正在路上。新增一个包只需运行下面的命令：",
    emptyHint: "然后按 docs/adding-a-package.md 放入固件并推送到 main，本页会自动出现它。",
    noMatchTitle: "没有匹配的烧录包",
    noMatchDesc: "换个关键词，或清除筛选条件再试试。",
    clearFilters: "清除筛选",
    loadErrorTitle: "烧录包索引加载失败",
    loadErrorDesc: "请检查网络连接后重试。",
    retry: "重试",
    stepsTitle: "三步完成烧录",
    step1Title: "用桌面版 Chrome / Edge 打开",
    step1Desc: "烧录依赖 WebSerial 能力，请使用桌面版 Chrome 或 Edge（89 及以上版本）。",
    step2Title: "连接 ESP32 屏幕设备",
    step2Desc: "用支持数据传输的 USB 线连接电脑与开发板，确认串口驱动已就绪。",
    step3Title: "点击「安装固件」并选择串口",
    step3Desc: "在弹窗中选择对应串口，等待进度条走完即可。首次烧录会提示擦除设备。",
    footerNote: "开源 · 共享 · 持续更新",
    footerBuilt: "由",
    footerBuiltBy: "构建 · 基于 ESP Web Tools",
    langButton: "EN",
    langButtonTitle: "Switch to English",
  },
  en: {
    docTitle: "ESP32 Screen Flasher Hub · ESP32 Screen Lab",
    brandSub: "SCREEN FLASHER HUB",
    navDocs: "Add a package",
    eyebrow: "ESP32 SCREEN LAB · WEB FLASHER",
    heroTitle: "ESP32 Screen Flasher Hub",
    heroLead:
      "One WebUI to manage and flash every little program built around an ESP32 display. Pick a package, plug in the cable, and flash straight from the browser — nothing to install.",
    serialChecking: "Checking browser…",
    serialOk: "WebSerial available · ready to flash",
    serialNo: "This browser does not support WebSerial",
    pkgCount: (n) => (n === 1 ? "1 flashing package" : `${n} flashing packages`),
    bannerTitle: "WebSerial is not available in this browser",
    bannerDesc:
      "Open this page in desktop Chrome or Edge (89+) to flash over USB. You can still download the firmware files below and flash them manually.",
    sectionTitle: "Firmware packages",
    sectionSub:
      "Every little flashing package is an independent sub-project — flash it or download it right here.",
    searchPlaceholder: "Search name, description or tag…",
    chipAll: "All",
    install: "Install firmware",
    slotsUnsupported: "Flashing unavailable in this browser",
    slotsNotAllowed: "Open over HTTPS to flash",
    espLoadFailed: "Failed to load the flasher component. Check your network and refresh.",
    docsLink: "Docs ↗",
    sourceLink: "Source ↗",
    filesSummary: (count, size) => `${count} firmware file${count === 1 ? "" : "s"} · ${size}`,
    updated: (date) => `Updated ${date}`,
    download: "Download",
    downloadTitle: "Download this firmware file",
    emptyTitle: "No packages yet",
    emptyDesc: "The first package is on its way. To add one, run:",
    emptyHint: "Then drop firmware in and push to main following docs/adding-a-package.md — it shows up here automatically.",
    noMatchTitle: "No matching packages",
    noMatchDesc: "Try another keyword, or clear the filters.",
    clearFilters: "Clear filters",
    loadErrorTitle: "Failed to load the package index",
    loadErrorDesc: "Check your network connection and try again.",
    retry: "Retry",
    stepsTitle: "Flash in three steps",
    step1Title: "Open in desktop Chrome / Edge",
    step1Desc: "Flashing relies on WebSerial. Use desktop Chrome or Edge (89+).",
    step2Title: "Connect the ESP32 display board",
    step2Desc: "Use a data-capable USB cable and make sure the serial driver is ready.",
    step3Title: "Click “Install firmware” and pick the port",
    step3Desc:
      "Choose the right serial port in the dialog and wait for the progress bar. The first flash prompts to erase the device.",
    footerNote: "Open source · Shared · Always improving",
    footerBuilt: "Built by",
    footerBuiltBy: "· Powered by ESP Web Tools",
    langButton: "中文",
    langButtonTitle: "切换到中文",
  },
};

const state = {
  lang: "zh",
  packages: [],
  tag: null,
  query: "",
  esp: "loading", // loading | ready | failed
  load: "loading", // loading | ready | error
  serial: "serial" in navigator,
};

/* ---------- DOM handles ---------- */

const $ = (id) => document.getElementById(id);
let dom = {};

function cacheDom() {
  dom = {
    langToggle: $("lang-toggle"),
    serialPill: $("serial-pill"),
    serialText: $("serial-text"),
    countPill: $("count-pill"),
    banner: $("browser-banner"),
    search: $("search"),
    chips: $("chips"),
    loading: $("loading-state"),
    packages: $("packages"),
    empty: $("empty-state"),
    noMatch: $("no-match"),
    error: $("error-state"),
    clearFilters: $("clear-filters"),
    retry: $("retry-btn"),
  };
}

/* ---------- i18n ---------- */

function detectLang() {
  try {
    const saved = localStorage.getItem("esplab.lang");
    if (saved === "zh" || saved === "en") return saved;
  } catch (_) {
    /* localStorage may be blocked */
  }
  const param = new URLSearchParams(location.search).get("lang");
  if (param === "zh" || param === "en") return param;
  const nav = (navigator.language || "zh").toLowerCase();
  return nav.startsWith("zh") ? "zh" : "en";
}

function t(key, ...args) {
  const val = I18N[state.lang][key];
  if (typeof val === "function") return val(...args);
  return val !== undefined ? val : key;
}

function applyStaticTexts() {
  document.documentElement.lang = state.lang === "zh" ? "zh-CN" : "en";
  document.title = t("docTitle");
  document.querySelectorAll("[data-i18n]").forEach((node) => {
    node.textContent = t(node.dataset.i18n);
  });
  document.querySelectorAll("[data-i18n-placeholder]").forEach((node) => {
    node.placeholder = t(node.dataset.i18nPlaceholder);
  });
  dom.langToggle.textContent = t("langButton");
  dom.langToggle.title = t("langButtonTitle");
  dom.langToggle.setAttribute("aria-label", t("langButtonTitle"));
}

/* ---------- Small helpers ---------- */

function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function pick(value) {
  if (!value) return "";
  if (typeof value === "string") return value;
  return value[state.lang] || value.zh || value.en || "";
}

function fmtSize(bytes) {
  const n = Number(bytes) || 0;
  if (n < 1024) return `${n} B`;
  if (n < 1024 * 1024) return `${(n / 1024).toFixed(1)} KB`;
  return `${(n / (1024 * 1024)).toFixed(2)} MB`;
}

function fmtOffset(offset) {
  const n = Number(offset) || 0;
  return `0x${n.toString(16).toUpperCase()}`;
}

/* ---------- Serial / browser capability ---------- */

function updateSerialUi() {
  const ok = state.serial;
  dom.serialPill.classList.toggle("ok", ok);
  dom.serialPill.classList.toggle("bad", !ok);
  dom.serialText.textContent = ok ? t("serialOk") : t("serialNo");
  dom.banner.classList.toggle("hidden", ok);
}

/* ---------- ESP Web Tools loader ---------- */

let espToolsPromise = null;

function loadEspWebTools() {
  if (espToolsPromise) return espToolsPromise;
  espToolsPromise = (async () => {
    if (customElements.get("esp-web-install-button")) return true;
    for (const src of ESP_WEB_TOOLS_SOURCES) {
      try {
        await import(/* webpackIgnore: true */ src);
        if (customElements.get("esp-web-install-button")) return true;
      } catch (err) {
        console.warn("[esp-lab] Failed to load ESP Web Tools from", src, err);
      }
    }
    return false;
  })();
  return espToolsPromise;
}

/* ---------- Packages index ---------- */

async function fetchPackages() {
  const res = await fetch(`packages.json?ts=${Date.now()}`, { cache: "no-store" });
  if (!res.ok) throw new Error(`HTTP ${res.status}`);
  const data = await res.json();
  if (!data || !Array.isArray(data.packages)) throw new Error("Malformed packages.json");
  return data.packages;
}

function filteredPackages() {
  const q = state.query.trim().toLowerCase();
  return state.packages.filter((pkg) => {
    const tags = Array.isArray(pkg.tags) ? pkg.tags : [];
    if (state.tag && !tags.includes(state.tag)) return false;
    if (!q) return true;
    const haystack = [
      pkg.id,
      pkg.version,
      pkg.chipFamily,
      pick({ zh: pkg.name?.zh, en: pkg.name?.en }),
      pick({ zh: pkg.description?.zh, en: pkg.description?.en }),
      ...tags,
    ]
      .join(" ")
      .toLowerCase();
    return haystack.includes(q);
  });
}

/* ---------- Rendering ---------- */

function showLoading() {
  dom.loading.classList.remove("hidden");
  dom.loading.setAttribute("aria-hidden", "false");
  dom.packages.replaceChildren();
  dom.empty.classList.add("hidden");
  dom.noMatch.classList.add("hidden");
  dom.error.classList.add("hidden");
  dom.chips.replaceChildren();
}

function renderChips() {
  dom.chips.replaceChildren();
  const tags = [...new Set(state.packages.flatMap((p) => (Array.isArray(p.tags) ? p.tags : [])))].sort();
  if (tags.length === 0) return;

  const makeChip = (label, value) => {
    const btn = el("button", "chip", label);
    btn.type = "button";
    btn.classList.toggle("active", state.tag === value);
    btn.setAttribute("aria-pressed", String(state.tag === value));
    btn.addEventListener("click", () => {
      state.tag = value;
      renderChips();
      renderList();
    });
    return btn;
  };

  dom.chips.append(makeChip(t("chipAll"), null));
  tags.forEach((tag) => dom.chips.append(makeChip(`#${tag}`, tag)));
}

function buildFileRow(pkg, file) {
  const row = el("div", "file-row");
  const base = String(file.path || "").split("/").pop() || "firmware.bin";
  row.append(el("span", "file-name", base));
  row.append(el("span", "file-offset", fmtOffset(file.offset)));
  row.append(el("span", "file-size", fmtSize(file.size)));

  const link = el("a", "file-dl", t("download"));
  link.href = `packages/${encodeURIComponent(pkg.id)}/${file.path}`;
  link.setAttribute("download", base);
  link.title = t("downloadTitle");
  row.append(link);
  return row;
}

function buildFiles(pkg) {
  const builds = Array.isArray(pkg.builds) ? pkg.builds : [];
  const allFiles = builds.flatMap((b) => (Array.isArray(b.files) ? b.files : []));
  if (allFiles.length === 0) return null;

  const total = allFiles.reduce((sum, f) => sum + (Number(f.size) || 0), 0);
  const details = el("details", "files");
  details.append(el("summary", "", t("filesSummary", allFiles.length, fmtSize(total))));

  builds.forEach((build) => {
    const files = Array.isArray(build.files) ? build.files : [];
    if (files.length === 0) return;
    const group = el("div", "file-group");
    if (builds.length > 1) {
      group.append(el("div", "file-group-label", build.chipFamily || pkg.chipFamily || ""));
    }
    files.forEach((file) => group.append(buildFileRow(pkg, file)));
    details.append(group);
  });

  return details;
}

function buildInstallControl(pkg) {
  const wrap = document.createDocumentFragment();

  if (state.esp === "ready") {
    const host = document.createElement("esp-web-install-button");
    host.setAttribute("manifest", pkg.manifest);

    const activate = el("button", "btn btn-primary", t("install"));
    activate.type = "button";
    activate.setAttribute("slot", "activate");

    const unsupported = el("span", "slot-note", t("slotsUnsupported"));
    unsupported.setAttribute("slot", "unsupported");

    const notAllowed = el("span", "slot-note", t("slotsNotAllowed"));
    notAllowed.setAttribute("slot", "not-allowed");

    host.append(activate, unsupported, notAllowed);
    wrap.append(host);
  } else if (state.esp === "failed") {
    const btn = el("button", "btn btn-primary", t("install"));
    btn.type = "button";
    btn.disabled = true;
    wrap.append(btn, el("span", "slot-note", t("espLoadFailed")));
  } else {
    const btn = el("button", "btn btn-primary", t("install"));
    btn.type = "button";
    btn.disabled = true;
    wrap.append(btn);
  }

  return wrap;
}

function buildCard(pkg) {
  const card = el("article", "card");
  card.dataset.packageId = pkg.id;

  /* Top badges */
  const top = el("div", "card-top");
  top.append(el("span", "badge version", `v${pkg.version}`));
  const chipText = pkg.flashSizeMB
    ? `${pkg.chipFamily} · ${pkg.flashSizeMB} MB`
    : pkg.chipFamily;
  top.append(el("span", "badge chip", chipText));
  if (pkg.updated) top.append(el("span", "badge date", t("updated", pkg.updated)));
  card.append(top);

  /* Title & description */
  card.append(el("h3", "card-title", pick(pkg.name)));
  card.append(el("p", "card-desc", pick(pkg.description)));

  /* Tags */
  const tags = Array.isArray(pkg.tags) ? pkg.tags : [];
  if (tags.length > 0) {
    const tagRow = el("div", "tags");
    tags.forEach((tag) => tagRow.append(el("span", "tag", `#${tag}`)));
    card.append(tagRow);
  }

  /* Install control */
  const actions = el("div", "card-actions");
  actions.append(buildInstallControl(pkg));
  card.append(actions);

  /* Firmware files */
  const files = buildFiles(pkg);
  if (files) card.append(files);

  /* Links */
  const links = el("div", "card-links");
  if (pkg.readme) {
    const docs = el("a", "", t("docsLink"));
    docs.href = `${REPO_URL}/blob/main/packages/${pkg.id}/README.md`;
    docs.target = "_blank";
    docs.rel = "noopener";
    links.append(docs);
  }
  const source = el("a", "", t("sourceLink"));
  source.href = `${REPO_URL}/tree/main/packages/${pkg.id}`;
  source.target = "_blank";
  source.rel = "noopener";
  links.append(source);
  card.append(links);

  return card;
}

function renderList() {
  dom.packages.replaceChildren();

  if (state.load === "loading") {
    showLoading();
    return;
  }

  if (state.load === "error") {
    dom.loading.classList.add("hidden");
    dom.empty.classList.add("hidden");
    dom.noMatch.classList.add("hidden");
    dom.error.classList.remove("hidden");
    dom.chips.replaceChildren();
    return;
  }

  dom.loading.classList.add("hidden");
  dom.error.classList.add("hidden");
  dom.loading.setAttribute("aria-hidden", "true");

  const total = state.packages.length;
  if (total === 0) {
    dom.empty.classList.remove("hidden");
    dom.noMatch.classList.add("hidden");
    return;
  }

  dom.empty.classList.add("hidden");
  const list = filteredPackages();
  if (list.length === 0) {
    dom.noMatch.classList.remove("hidden");
    return;
  }
  dom.noMatch.classList.add("hidden");
  list.forEach((pkg) => dom.packages.append(buildCard(pkg)));
}

function renderAll() {
  updateSerialUi();
  dom.countPill.textContent = state.load === "ready" ? t("pkgCount", state.packages.length) : "—";
  renderChips();
  renderList();
}

/* ---------- Data loading ---------- */

async function reloadPackages() {
  state.load = "loading";
  showLoading();
  try {
    state.packages = await fetchPackages();
    state.load = "ready";
  } catch (err) {
    console.error("[esp-lab] Failed to load packages.json", err);
    state.packages = [];
    state.load = "error";
  }
  renderAll();
}

/* ---------- Events & boot ---------- */

function bindEvents() {
  dom.langToggle.addEventListener("click", () => {
    state.lang = state.lang === "zh" ? "en" : "zh";
    try {
      localStorage.setItem("esplab.lang", state.lang);
    } catch (_) {
      /* ignore */
    }
    applyStaticTexts();
    renderAll();
  });

  dom.search.addEventListener("input", () => {
    state.query = dom.search.value;
    renderList();
  });

  dom.clearFilters.addEventListener("click", () => {
    state.query = "";
    state.tag = null;
    dom.search.value = "";
    renderChips();
    renderList();
  });

  dom.retry.addEventListener("click", () => {
    reloadPackages();
  });
}

async function init() {
  state.lang = detectLang();
  cacheDom();
  bindEvents();
  applyStaticTexts();
  updateSerialUi();
  showLoading();

  const espPromise = loadEspWebTools();
  await reloadPackages(); // renders once with esp still "loading"
  state.esp = (await espPromise) ? "ready" : "failed";
  renderAll();
}

init();
