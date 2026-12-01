(function () {
  var badge = document.getElementById('badge');
  var shapeEl = document.getElementById('shape');
  var sizeEl = document.getElementById('size');
  var sizeVal = document.getElementById('sizeVal');
  var colorEl = document.getElementById('color');
  var countEl = document.getElementById('count');
  var lastEvtEl = document.getElementById('lastEvt');

  badge.textContent = (window.LibGraph && LibGraph.backend)
    ? ('backend: ' + LibGraph.backend)
    : 'sin puente';

  sizeEl.addEventListener('input', function () {
    sizeVal.textContent = sizeEl.value;
  });

  document.getElementById('addBtn').addEventListener('click', function () {
    var payload = shapeEl.value + ',' + sizeEl.value + ',' + colorEl.value;
    LibGraph.invoke('add_shape', payload, function (res) {
      if (res && typeof res.count === 'number') {
        countEl.textContent = String(res.count);
      }
      LibGraph.message('Agregada figura: ' + payload);
    });
  });

  document.getElementById('clearBtn').addEventListener('click', function () {
    LibGraph.invoke('clear_canvas', '', function (res) {
      if (res && typeof res.count === 'number') {
        countEl.textContent = String(res.count);
      }
    });
  });

  LibGraph.on('canvas_update', function (info) {
    if (!info) return;
    countEl.textContent = String(info.count);
    lastEvtEl.textContent = info.event || 'ok';
  });
})();
