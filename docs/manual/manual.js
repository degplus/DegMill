(function () {
  "use strict";

  const SUPPORTED_LANGS = ["en", "pt", "es"];
  const STORAGE_KEY = "degmill_lang";

  const state = {
    lang: "en",
    pageId: "",
    targetId: null,
    isParamTarget: false,
    searchMatches: [],
    selectedSearchIdx: -1,
    scrollObserver: null
  };

  function resolveInitialLanguage() {
    const params = new URLSearchParams(window.location.search);
    const paramLang = (params.get("lang") || "").toLowerCase();
    if (SUPPORTED_LANGS.includes(paramLang)) {
      return paramLang;
    }
    try {
      const saved = (localStorage.getItem(STORAGE_KEY) || localStorage.getItem("degmill_site_lang") || "").toLowerCase();
      if (SUPPORTED_LANGS.includes(saved)) {
        return saved;
      }
    } catch (_) {
      // Ignore storage restrictions.
    }
    const list = Array.isArray(navigator.languages) && navigator.languages.length
      ? navigator.languages
      : [navigator.language || "en"];
    for (let i = 0; i < list.length; i++) {
      const navLang = String(list[i] || "").toLowerCase();
      if (navLang.startsWith("pt")) return "pt";
      if (navLang.startsWith("es")) return "es";
      if (navLang.startsWith("en")) return "en";
    }
    return "en";
  }

  function getPack(lang) {
    const all = window.DEGMILL_MANUAL_CONTENT || {};
    return all[lang] || all.en;
  }

  function getGroups(pack) {
    if (!pack) return [];
    if (Array.isArray(pack.groups)) return pack.groups;
    if (Array.isArray(pack.chapters)) {
      return [{ id: "chapters", num: "01", title: (pack.ui && pack.ui.chaptersTitle) || "Manual", pages: pack.chapters }];
    }
    return [];
  }

  function flattenPages(pack) {
    const flat = [];
    getGroups(pack).forEach(function (grp) {
      (grp.pages || []).forEach(function (page) {
        flat.push({ group: grp, page: page });
      });
    });
    return flat;
  }

  function escapeHtml(text) {
    return String(text || "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  function stripHtml(html) {
    return String(html || "")
      .replace(/<[^>]+>/g, " ")
      .replace(/\s+/g, " ")
      .trim();
  }

  function normalizeText(value) {
    return String(value || "")
      .toLowerCase()
      .normalize("NFD")
      .replace(/[\u0300-\u036f]/g, "");
  }

  function updateLanguageLinks(lang) {
    const homeHref = "../?lang=" + encodeURIComponent(lang);
    const homeLink = document.getElementById("ui-home-link");
    const brandLink = document.getElementById("brand-home-link");
    if (homeLink) homeLink.setAttribute("href", homeHref);
    if (brandLink) brandLink.setAttribute("href", homeHref);

    document.querySelectorAll(".lang-btn").forEach(function (btn) {
      const isCurrent = btn.getAttribute("data-lang") === lang;
      btn.setAttribute("aria-pressed", isCurrent ? "true" : "false");
    });

    document.documentElement.lang = lang === "pt" ? "pt-BR" : (lang === "es" ? "es" : "en");

    try {
      localStorage.setItem(STORAGE_KEY, lang);
    } catch (_) {
      // Ignore storage access errors.
    }

    const url = new URL(window.location.href);
    url.searchParams.set("lang", lang);
    window.history.replaceState(null, "", url.toString());
  }

  function findTargetFromHash() {
    const rawHash = decodeURIComponent((window.location.hash || "").replace(/^#/, ""));
    if (!rawHash) return null;
    const flat = flattenPages(getPack(state.lang));
    for (let i = 0; i < flat.length; i++) {
      const page = flat[i].page;
      if (page.id === rawHash) {
        return { pageId: page.id, targetId: null, isParam: false };
      }
      const sections = page.sections || [];
      for (let j = 0; j < sections.length; j++) {
        const sec = sections[j];
        if (sec.id === rawHash) {
          return { pageId: page.id, targetId: sec.id, isParam: false };
        }
        const params = sec.params || [];
        for (let k = 0; k < params.length; k++) {
          if (params[k].id === rawHash) {
            return { pageId: page.id, targetId: params[k].id, isParam: true };
          }
        }
      }
    }
    return null;
  }

  function applyUiStrings(pack) {
    const ui = pack.ui || {};
    document.title = (ui.pageTitle || "DegMill User Manual") + " — DegMill";
    const setText = function (id, txt) {
      const el = document.getElementById(id);
      if (el && txt) el.textContent = txt;
    };
    setText("ui-badge", ui.badge);
    setText("ui-home-link", ui.homeLink);
    setText("ui-search-btn", ui.searchBtn);
    setText("ui-chapters-title", ui.modulesTitle || ui.chaptersTitle);
    setText("ui-toc-title", ui.tocTitle);
    setText("search-dialog-title", ui.searchTitle);
    setText("ui-search-hint", ui.searchFooterHint);
    setText("ui-footer-copy", ui.footerCopyright);
    setText("ui-footer-license", ui.footerLicense);
    setText("ui-footer-repo", ui.footerRepo);
    setText("ui-footer-bugs", ui.footerBugs);

    const searchInput = document.getElementById("search-input");
    if (searchInput && ui.searchPlaceholder) {
      searchInput.setAttribute("placeholder", ui.searchPlaceholder);
      searchInput.setAttribute("aria-label", ui.searchTitle || ui.searchPlaceholder);
    }
    const drawerBtn = document.getElementById("drawer-toggle");
    if (drawerBtn && ui.menuBtnLabel) {
      drawerBtn.setAttribute("aria-label", ui.menuBtnLabel);
    }
  }

  function renderSidebar(pack) {
    const nav = document.getElementById("chapter-nav");
    if (!nav) return;
    const groups = getGroups(pack);
    nav.innerHTML = groups.map(function (grp) {
      const containsActive = (grp.pages || []).some(function (p) { return p.id === state.pageId; });
      const pagesHtml = (grp.pages || []).map(function (p) {
        const current = p.id === state.pageId ? ' aria-current="page"' : "";
        return (
          '<a class="chapter-link" href="#' + escapeHtml(p.id) + '" data-page="' + escapeHtml(p.id) + '"' + current + ">" +
          "<span>" + escapeHtml(p.title) + "</span>" +
          "</a>"
        );
      }).join("");

      return (
        '<details class="nav-group" data-group="' + escapeHtml(grp.id) + '"' + (containsActive ? " open" : "") + ">" +
        '<summary class="nav-group-summary"><span class="nav-group-label"><span class="chapter-num">' + escapeHtml(grp.num) + "</span><span>" + escapeHtml(grp.title) + "</span></span></summary>" +
        '<div class="nav-group-pages">' + pagesHtml + "</div>" +
        "</details>"
      );
    }).join("");
  }

  function setupScrollspy() {
    const tocNav = document.getElementById("toc-nav");
    if (!tocNav) return;
    const links = Array.from(tocNav.querySelectorAll("a"));
    if (!links.length) return;

    if (state.scrollObserver) {
      state.scrollObserver.disconnect();
      state.scrollObserver = null;
    }

    const targets = links.map(function (a) {
      const id = (a.getAttribute("href") || "").replace(/^#/, "");
      return document.getElementById(id);
    });

    const syncAriaCurrent = function (activeIdx) {
      links.forEach(function (link, idx) {
        const isCurrent = idx === activeIdx;
        link.setAttribute("aria-current", isCurrent ? "true" : "false");
        if (!CSS.supports("scroll-target-group: auto")) {
          link.classList.toggle("target-current", isCurrent);
        }
      });
    };

    const detectVisibleIdx = function () {
      let bestIdx = 0;
      const threshold = 130;
      for (let i = 0; i < targets.length; i++) {
        const el = targets[i];
        if (!el) continue;
        if (el.getBoundingClientRect().top <= threshold) {
          bestIdx = i;
        }
      }
      syncAriaCurrent(bestIdx);
    };

    if (CSS.supports("scroll-target-group: auto")) {
      detectVisibleIdx();
      return;
    }

    const observer = new IntersectionObserver(function () {
      detectVisibleIdx();
    }, { rootMargin: "-84px 0px -65% 0px", threshold: [0, 1] });

    targets.forEach(function (el) {
      if (el) observer.observe(el);
    });
    state.scrollObserver = observer;
    detectVisibleIdx();
  }

  function renderParamsTable(params, ui) {
    if (!Array.isArray(params) || !params.length) return "";
    const colName = escapeHtml(ui.paramColName || "Parameter");
    const colUnit = escapeHtml(ui.paramColUnit || "Options / Unit");
    const colDesc = escapeHtml(ui.paramColDesc || "Behavior & Machining Effect");

    const rowsHtml = params.map(function (p) {
      const unitCell = p.unit
        ? '<span class="param-unit-chip">' + escapeHtml(p.unit) + "</span>"
        : '<span class="param-unit-chip">—</span>';
      return (
        '<tr class="param-row" id="' + escapeHtml(p.id) + '" tabindex="-1">' +
        '<td class="param-name-cell">' + escapeHtml(p.name) + "</td>" +
        '<td class="param-unit-cell">' + unitCell + "</td>" +
        "<td>" + p.desc + "</td>" +
        "</tr>"
      );
    }).join("");

    return (
      '<div class="table-wrap"><table class="manual-table param-table">' +
      "<thead><tr><th>" + colName + "</th><th>" + colUnit + "</th><th>" + colDesc + "</th></tr></thead>" +
      "<tbody>" + rowsHtml + "</tbody>" +
      "</table></div>"
    );
  }

  function highlightAndFocusTarget(targetId, isParam) {
    if (!targetId) return;
    const target = document.getElementById(targetId);
    if (!target) return;
    target.scrollIntoView({ behavior: "smooth", block: isParam ? "center" : "start" });
    target.focus({ preventScroll: true });
    if (isParam) {
      document.querySelectorAll("tr.param-row.is-highlighted").forEach(function (r) {
        r.classList.remove("is-highlighted");
      });
      target.classList.add("is-highlighted");
      setTimeout(function () {
        target.classList.remove("is-highlighted");
      }, 2600);
    }
  }

  function renderArticle(pack, shouldScroll) {
    const ui = pack.ui || {};
    const flat = flattenPages(pack);
    if (!flat.length) return;

    let idx = flat.findIndex(function (item) { return item.page.id === state.pageId; });
    if (idx < 0) idx = 0;

    const entry = flat[idx];
    const grp = entry.group;
    const page = entry.page;
    state.pageId = page.id;

    const articleEl = document.getElementById("manual-article");
    const tocNav = document.getElementById("toc-nav");
    if (!articleEl || !tocNav) return;

    const sectionsHtml = (page.sections || []).map(function (sec) {
      const introHtml = sec.intro || "";
      const paramsHtml = renderParamsTable(sec.params, ui);
      const bodyHtml = sec.body || "";
      return (
        '<section class="manual-section">' +
        '<h2 id="' + escapeHtml(sec.id) + '" tabindex="-1">' + sec.title + "</h2>" +
        introHtml +
        paramsHtml +
        bodyHtml +
        "</section>"
      );
    }).join("");

    const prevEntry = idx > 0 ? flat[idx - 1] : null;
    const nextEntry = idx < flat.length - 1 ? flat[idx + 1] : null;

    let prevNextHtml = '<nav class="prev-next-nav" aria-label="Page navigation">';
    if (prevEntry) {
      prevNextHtml +=
        '<a class="pn-card" href="#' + escapeHtml(prevEntry.page.id) + '" data-page="' + escapeHtml(prevEntry.page.id) + '">' +
        '<span class="pn-label">← ' + escapeHtml(ui.prevLabel || "Previous") + "</span>" +
        '<span class="pn-title">' + escapeHtml(prevEntry.page.title) + "</span>" +
        "</a>";
    } else {
      prevNextHtml += "<div></div>";
    }
    if (nextEntry) {
      prevNextHtml +=
        '<a class="pn-card is-next" href="#' + escapeHtml(nextEntry.page.id) + '" data-page="' + escapeHtml(nextEntry.page.id) + '">' +
        '<span class="pn-label">' + escapeHtml(ui.nextLabel || "Next") + " →</span>" +
        '<span class="pn-title">' + escapeHtml(nextEntry.page.title) + "</span>" +
        "</a>";
    } else {
      prevNextHtml += "<div></div>";
    }
    prevNextHtml += "</nav>";

    const metaItems = [];
    if (page.meta) {
      if (page.meta.menu) {
        metaItems.push('<span class="page-meta-item"><span class="page-meta-label">' + escapeHtml(ui.metaMenu || "Menu") + ':</span> <span class="menu-path">' + escapeHtml(page.meta.menu) + "</span></span>");
      }
      if (page.meta.shortcut) {
        metaItems.push('<span class="page-meta-item"><span class="page-meta-label">' + escapeHtml(ui.metaShortcut || "Shortcut") + ':</span> <kbd>' + escapeHtml(page.meta.shortcut) + "</kbd></span>");
      }
      if (page.meta.dock) {
        metaItems.push('<span class="page-meta-item"><span class="page-meta-label">' + escapeHtml(ui.metaDock || "Panel") + ':</span> <strong>' + escapeHtml(page.meta.dock) + "</strong></span>");
      }
    }
    const metaBarHtml = metaItems.length ? '<div class="page-meta-bar">' + metaItems.join("") + "</div>" : "";

    const kickerText = grp.num + ". " + grp.title + "  •  " + (idx + 1) + " / " + flat.length;
    articleEl.innerHTML =
      '<div class="article-header">' +
      '<span class="chapter-kicker">' + escapeHtml(kickerText) + "</span>" +
      "<h1>" + escapeHtml(page.title) + "</h1>" +
      '<p class="article-lead">' + escapeHtml(page.lead) + "</p>" +
      metaBarHtml +
      "</div>" +
      sectionsHtml +
      prevNextHtml;

    tocNav.innerHTML = (page.sections || []).map(function (sec) {
      return '<a href="#' + escapeHtml(sec.id) + '">' + stripHtml(sec.title) + "</a>";
    }).join("");

    renderSidebar(pack);
    setupScrollspy();

    if (shouldScroll && state.targetId) {
      highlightAndFocusTarget(state.targetId, state.isParamTarget);
    } else if (shouldScroll) {
      window.scrollTo({ top: 0, behavior: "smooth" });
    }
  }

  function closeDrawer() {
    const sidebar = document.getElementById("chapter-sidebar");
    const backdrop = document.getElementById("sidebar-backdrop");
    const toggle = document.getElementById("drawer-toggle");
    if (sidebar) sidebar.classList.remove("is-open");
    if (backdrop) backdrop.classList.remove("is-open");
    if (toggle) toggle.setAttribute("aria-expanded", "false");
  }

  function openDrawer() {
    const sidebar = document.getElementById("chapter-sidebar");
    const backdrop = document.getElementById("sidebar-backdrop");
    const toggle = document.getElementById("drawer-toggle");
    if (sidebar) sidebar.classList.add("is-open");
    if (backdrop) backdrop.classList.add("is-open");
    if (toggle) toggle.setAttribute("aria-expanded", "true");
  }

  function navigateTo(pageId, targetId, isParam, updateHash) {
    state.pageId = pageId;
    state.targetId = targetId || null;
    state.isParamTarget = Boolean(isParam);
    const pack = getPack(state.lang);
    renderArticle(pack, true);
    closeDrawer();
    if (updateHash !== false) {
      const targetHash = "#" + (state.targetId || state.pageId);
      if (window.location.hash !== targetHash) {
        window.history.pushState(null, "", targetHash);
      }
    }
  }

  function makeSnippet(text, terms) {
    const clean = stripHtml(text);
    const norm = normalizeText(clean);
    const hitIdx = terms.length ? norm.indexOf(terms[0]) : -1;
    let snippet = clean.slice(0, 145);
    if (hitIdx > 38) {
      const start = Math.max(0, hitIdx - 38);
      snippet = (start > 0 ? "..." : "") + clean.slice(start, start + 145);
    }
    if (snippet.length < clean.length && !snippet.endsWith("...")) snippet += "...";
    return snippet;
  }

  function performSearch(queryText) {
    const pack = getPack(state.lang);
    const ui = pack.ui || {};
    const resultsEl = document.getElementById("search-results");
    if (!resultsEl) return;

    const q = normalizeText(queryText).trim();
    if (!q) {
      state.searchMatches = [];
      state.selectedSearchIdx = -1;
      resultsEl.innerHTML = '<div class="search-empty">' + escapeHtml(ui.searchEmpty || "") + "</div>";
      return;
    }

    const terms = q.split(/\s+/).filter(Boolean);
    const scored = [];
    const flat = flattenPages(pack);

    flat.forEach(function (item) {
      const grp = item.group;
      const page = item.page;
      const pageTitleNorm = normalizeText(page.title);
      const grpTitleNorm = normalizeText(grp.title);

      (page.sections || []).forEach(function (sec) {
        const secTitlePlain = stripHtml(sec.title);
        const secTitleNorm = normalizeText(secTitlePlain);
        const secKwNorm = normalizeText((sec.keywords || []).join(" "));
        const secTextPlain = stripHtml((sec.intro || "") + " " + (sec.body || ""));
        const secTextNorm = normalizeText(secTextPlain);
        const secHay = secTitleNorm + " " + secKwNorm + " " + secTextNorm + " " + pageTitleNorm + " " + grpTitleNorm;

        // 1. Score individual parameters first (highest precision)
        (sec.params || []).forEach(function (p) {
          const pNameNorm = normalizeText(p.name);
          const pUnitNorm = normalizeText(p.unit || "");
          const pDescPlain = stripHtml(p.desc);
          const pDescNorm = normalizeText(pDescPlain);
          const pKwNorm = normalizeText((p.keywords || []).join(" "));
          const pHay = pNameNorm + " " + pUnitNorm + " " + pKwNorm + " " + pDescNorm + " " + pageTitleNorm + " " + secTitleNorm;

          if (!terms.every(function (t) { return pHay.includes(t); })) return;

          let score = 10;
          terms.forEach(function (t) {
            if (pNameNorm === t) score += 40;
            else if (pNameNorm.includes(t)) score += 24;
            if (pKwNorm.includes(t)) score += 16;
            if (pUnitNorm.includes(t)) score += 8;
            if (pDescNorm.includes(t)) score += 6;
            if (pageTitleNorm.includes(t)) score += 4;
          });

          scored.push({
            score: score,
            kind: "param",
            kindLabel: ui.hitKindParam || "Parameter",
            pageId: page.id,
            targetId: p.id,
            isParam: true,
            breadcrumb: page.title + " › " + secTitlePlain,
            title: p.name + (p.unit ? " (" + p.unit + ")" : ""),
            snippet: makeSnippet(pDescPlain, terms)
          });
        });

        // 2. Score section heading & prose
        if (terms.every(function (t) { return secHay.includes(t); })) {
          let score = 0;
          terms.forEach(function (t) {
            if (secTitleNorm.includes(t)) score += 16;
            if (pageTitleNorm.includes(t)) score += 14;
            if (secKwNorm.includes(t)) score += 10;
            if (secTextNorm.includes(t)) score += 3;
          });
          if (score > 0) {
            scored.push({
              score: score,
              kind: "section",
              kindLabel: ui.hitKindSection || "Section",
              pageId: page.id,
              targetId: sec.id,
              isParam: false,
              breadcrumb: grp.num + ". " + grp.title + " › " + page.title,
              title: secTitlePlain,
              snippet: makeSnippet(secTextPlain || page.lead, terms)
            });
          }
        }
      });
    });

    scored.sort(function (a, b) { return b.score - a.score; });
    state.searchMatches = scored.slice(0, 24);
    state.selectedSearchIdx = state.searchMatches.length ? 0 : -1;

    if (!state.searchMatches.length) {
      resultsEl.innerHTML = '<div class="search-empty">' + escapeHtml(ui.searchNoMatch || "") + "</div>";
      return;
    }

    resultsEl.innerHTML = state.searchMatches.map(function (hit, i) {
      const cls = i === state.selectedSearchIdx ? "search-hit is-selected" : "search-hit";
      const kindCls = hit.kind === "param" ? "search-hit-kind is-param" : "search-hit-kind";
      return (
        '<button type="button" class="' + cls + '" role="option" data-hit-index="' + i + '" aria-selected="' + (i === state.selectedSearchIdx ? "true" : "false") + '">' +
        '<div class="search-hit-head">' +
        '<span class="search-hit-meta">' + escapeHtml(hit.breadcrumb) + "</span>" +
        '<span class="' + kindCls + '">' + escapeHtml(hit.kindLabel) + "</span>" +
        "</div>" +
        '<div class="search-hit-title">' + escapeHtml(hit.title) + "</div>" +
        '<div class="search-hit-snippet">' + escapeHtml(hit.snippet) + "</div>" +
        "</button>"
      );
    }).join("");
  }

  function updateSearchSelection(newIdx) {
    if (!state.searchMatches.length) return;
    const len = state.searchMatches.length;
    state.selectedSearchIdx = ((newIdx % len) + len) % len;
    const items = document.querySelectorAll("#search-results .search-hit");
    items.forEach(function (item, idx) {
      const active = idx === state.selectedSearchIdx;
      item.classList.toggle("is-selected", active);
      item.setAttribute("aria-selected", active ? "true" : "false");
      if (active) item.scrollIntoView({ block: "nearest" });
    });
  }

  function openSearchModal() {
    const dialog = document.getElementById("search-dialog");
    const input = document.getElementById("search-input");
    if (!dialog || !dialog.showModal) return;
    if (!dialog.open) {
      dialog.showModal();
    }
    if (input) {
      performSearch(input.value || "");
      input.focus();
      input.select();
    }
  }

  function closeSearchModal() {
    const dialog = document.getElementById("search-dialog");
    if (dialog && dialog.open) {
      dialog.close();
    }
  }

  function jumpToSearchHit(index) {
    const hit = state.searchMatches[index];
    if (!hit) return;
    closeSearchModal();
    navigateTo(hit.pageId, hit.targetId, hit.isParam, true);
  }

  function bindEvents() {
    document.querySelectorAll(".lang-btn").forEach(function (btn) {
      btn.addEventListener("click", function () {
        const nextLang = btn.getAttribute("data-lang");
        if (!SUPPORTED_LANGS.includes(nextLang) || nextLang === state.lang) return;
        state.lang = nextLang;
        updateLanguageLinks(state.lang);
        const pack = getPack(state.lang);
        applyUiStrings(pack);
        renderArticle(pack, false);
      });
    });

    const chapterNav = document.getElementById("chapter-nav");
    if (chapterNav) {
      chapterNav.addEventListener("click", function (ev) {
        const link = ev.target.closest("a[data-page]");
        if (!link) return;
        ev.preventDefault();
        navigateTo(link.getAttribute("data-page"), null, false, true);
      });
    }

    const articleEl = document.getElementById("manual-article");
    if (articleEl) {
      articleEl.addEventListener("click", function (ev) {
        const link = ev.target.closest("a[data-page]");
        if (!link) return;
        ev.preventDefault();
        navigateTo(link.getAttribute("data-page"), null, false, true);
      });
    }

    const drawerBtn = document.getElementById("drawer-toggle");
    const backdrop = document.getElementById("sidebar-backdrop");
    if (drawerBtn) {
      drawerBtn.addEventListener("click", function () {
        const sidebar = document.getElementById("chapter-sidebar");
        if (sidebar && sidebar.classList.contains("is-open")) {
          closeDrawer();
        } else {
          openDrawer();
        }
      });
    }
    if (backdrop) {
      backdrop.addEventListener("click", closeDrawer);
    }

    const searchTrigger = document.getElementById("search-trigger");
    if (searchTrigger) {
      searchTrigger.addEventListener("click", openSearchModal);
    }
    const searchCloseBtn = document.getElementById("search-close-btn");
    if (searchCloseBtn) {
      searchCloseBtn.addEventListener("click", closeSearchModal);
    }

    const searchInput = document.getElementById("search-input");
    if (searchInput) {
      searchInput.addEventListener("input", function () {
        performSearch(searchInput.value);
      });
      searchInput.addEventListener("keydown", function (ev) {
        if (ev.key === "ArrowDown") {
          ev.preventDefault();
          updateSearchSelection(state.selectedSearchIdx + 1);
        } else if (ev.key === "ArrowUp") {
          ev.preventDefault();
          updateSearchSelection(state.selectedSearchIdx - 1);
        } else if (ev.key === "Enter" && state.selectedSearchIdx >= 0) {
          ev.preventDefault();
          jumpToSearchHit(state.selectedSearchIdx);
        }
      });
    }

    const searchResults = document.getElementById("search-results");
    if (searchResults) {
      searchResults.addEventListener("click", function (ev) {
        const btn = ev.target.closest("[data-hit-index]");
        if (!btn) return;
        jumpToSearchHit(Number(btn.getAttribute("data-hit-index")));
      });
    }

    // Modern Web Guidance light-dismiss fallback only when HTMLDialogElement.closedBy is unsupported.
    const dialog = document.getElementById("search-dialog");
    if (dialog && !("closedBy" in HTMLDialogElement.prototype)) {
      let pointerDownOutside = false;
      dialog.addEventListener("pointerdown", function (ev) {
        if (ev.target !== dialog) {
          pointerDownOutside = false;
          return;
        }
        const rect = dialog.getBoundingClientRect();
        pointerDownOutside = (
          ev.clientX < rect.left ||
          ev.clientX > rect.right ||
          ev.clientY < rect.top ||
          ev.clientY > rect.bottom
        );
      });
      dialog.addEventListener("pointerup", function (ev) {
        if (ev.target === dialog && pointerDownOutside) {
          dialog.close();
        }
        pointerDownOutside = false;
      });
    }

    document.addEventListener("keydown", function (ev) {
      const dialogEl = document.getElementById("search-dialog");
      const activeTag = document.activeElement ? document.activeElement.tagName : "";
      const isEditingText = activeTag === "INPUT" || activeTag === "TEXTAREA";

      if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === "k") {
        ev.preventDefault();
        openSearchModal();
      } else if (ev.key === "/" && !isEditingText && !(dialogEl && dialogEl.open)) {
        ev.preventDefault();
        openSearchModal();
      }
    });

    if (CSS.supports("scroll-target-group: auto")) {
      document.addEventListener("scrollend", setupScrollspy);
    }

    window.addEventListener("hashchange", function () {
      const target = findTargetFromHash();
      if (target) {
        navigateTo(target.pageId, target.targetId, target.isParam, false);
      }
    });
  }

  function init() {
    state.lang = resolveInitialLanguage();
    updateLanguageLinks(state.lang);
    const pack = getPack(state.lang);
    const flat = flattenPages(pack);
    if (!pack || !flat.length) return;

    const hashTarget = findTargetFromHash();
    if (hashTarget) {
      state.pageId = hashTarget.pageId;
      state.targetId = hashTarget.targetId;
      state.isParamTarget = hashTarget.isParam;
    } else {
      state.pageId = flat[0].page.id;
    }

    applyUiStrings(pack);
    renderArticle(pack, Boolean(state.targetId));
    bindEvents();
  }

  document.addEventListener("DOMContentLoaded", init);
})();
