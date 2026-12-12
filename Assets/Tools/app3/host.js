/* App3 宿主桥接：按 URL 中的 tool 参数打开原白板的网页工具 */
(function () {
  'use strict';

  try { localStorage.setItem('easinote_autonew', '1'); } catch (e) {}

  function post(type, payload) {
    try {
      if (window.chrome && window.chrome.webview) {
        window.chrome.webview.postMessage(Object.assign({ type: type }, payload || {}));
      }
    } catch (e) {}
  }

  // 插件可用此桥接对象；不提供任何本地文件系统读写能力
  window.app3 = {
    openExternal: function (url) { post('openExternal', { url: String(url || '') }); },
    notify: function (message) { post('notify', { message: String(message || '') }); },
    savePng: function (dataUrl, name) { post('savePng', { data: String(dataUrl || ''), name: String(name || '图片.png') }); },
    closeTool: function () { post('closeTool'); },
    setEnabled: function () { post('notify', { message: '插件状态请在设置页中修改' }); }
  };

  // 外链一律交给系统浏览器打开，避免把窗口导航到不可信页面
  document.addEventListener('click', function (e) {
    var a = e.target && e.target.closest ? e.target.closest('a[href^="http"]') : null;
    if (!a) return;
    e.preventDefault();
    window.app3.openExternal(a.href);
  }, true);

  var tool = new URLSearchParams(location.search).get('tool') || '';

  var SUBJECTS = {
    hanzi: 'hanzi', pinyin: 'pinyin', poem: 'poem', dictation: 'dictation',
    geometry: 'geometry', func: 'func', formula: 'formula',
    rule: 'rule', ipa: 'ipa', dict: 'dict',
    chem: 'chem', planet: 'planet', mindmap: 'mindmap'
  };

  // 返回 true 表示已成功启动（或无需启动）；false 表示对应 API 还没就绪，需要重试
  function launch() {
    try {
      if (SUBJECTS[tool] && window.EN10Subjects && window.EN10Subjects[SUBJECTS[tool]]) {
        window.EN10Subjects[SUBJECTS[tool]]();
        return true;
      } else if (tool === 'timer' && window.EN10Timer) {
        window.EN10Timer.open();
        return true;
      } else if (tool === 'picker' && window.EN10Picker) {
        window.EN10Picker.open();
        return true;
      } else if (tool === 'bib' && window.EN10Board) {
        window.EN10Board.open();
        return true;
      } else if (tool === 'camera') {
        var btn = document.getElementById('btn-camera');
        if (btn) { btn.click(); return true; }
        return false;
      } else if (tool === 'piano' && window.EN10Piano) {
        window.EN10Piano.open();
        return true;
      } else if (tool === 'web' && window.EN10) {
        window.EN10.openWeb();
        return true;
      } else if (!tool) {
        return true;
      }
      return false;
    } catch (err) {
      post('notify', { message: '工具启动失败：' + (err && err.message ? err.message : err) });
      return true;
    }
  }

  // 原应用的 EN10* API 初始化时机不确定，轮询重试直到就绪（最多约 10 秒）
  var tries = 0;
  function attempt() {
    tries++;
    if (launch()) return;
    if (tries >= 40) {
      post('notify', { message: '工具「' + tool + '」尚未就绪，请稍后重试' });
      return;
    }
    setTimeout(attempt, 250);
  }

  function ready() { setTimeout(attempt, 120); }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', ready);
  else ready();
})();
