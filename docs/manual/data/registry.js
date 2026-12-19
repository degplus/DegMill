(function () {
  "use strict";

  window.DEGMILL_MANUAL_CONTENT = window.DEGMILL_MANUAL_CONTENT || {
    en: { ui: {}, groups: [] },
    pt: { ui: {}, groups: [] },
    es: { ui: {}, groups: [] }
  };

  function ensureLangPack(lang) {
    if (!window.DEGMILL_MANUAL_CONTENT[lang]) {
      window.DEGMILL_MANUAL_CONTENT[lang] = { ui: {}, groups: [] };
    }
    return window.DEGMILL_MANUAL_CONTENT[lang];
  }

  window.registerDegMillManualUi = function (lang, uiObj) {
    const pack = ensureLangPack(lang);
    pack.ui = Object.assign({}, pack.ui, uiObj || {});
  };

  window.registerDegMillManualModule = function (lang, modObj) {
    const pack = ensureLangPack(lang);
    if (!modObj || !modObj.id) return;
    const idx = pack.groups.findIndex(function (g) { return g.id === modObj.id; });
    if (idx >= 0) {
      pack.groups[idx] = modObj;
    } else {
      pack.groups.push(modObj);
    }
    pack.groups.sort(function (a, b) {
      return String(a.num || "").localeCompare(String(b.num || ""));
    });
  };
})();
