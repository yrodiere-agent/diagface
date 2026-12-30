var weather = {
  kind: 5,
  category: "weather",
  item: "location",
  text: "temperature",
  shape: "shortText",
  after: "condition",
};
var defaults = {
  rows: [weather, { kind: 1 }, {}, {}, {}, { kind: 2 }, {}, {}],
  pairs: [{}, {}, {}, { kind: 3 }],
  merged: [false, false, false, true],
};
var config = JSON.parse(
  localStorage.getItem("horizontal") || JSON.stringify(defaults)
);
var subscriptions = [],
  pending = {},
  busy = false;

function flush() {
  var key = pending.style ? "style" : pending.preview ? "preview" : Object.keys(pending)[0];
  if (busy || key === undefined) return;
  var bytes = pending[key];
  delete pending[key];
  busy = true;
  Pebble.sendAppMessage(
    (key === "style" || key === "preview") ? { ClockStyle: bytes } : { Slot: Number(key), Reading: bytes },
    function () {
      busy = false;
      flush();
    },
    function () {
      if (key !== "preview" && !pending[key]) pending[key] = bytes;
      setTimeout(function () {
        busy = false;
        flush();
      }, 1000);
    }
  );
}

function decode64(input) {
  var alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  var result = [],
    bits = 0,
    acc = 0;
  for (var i = 0; i < input.length && input[i] !== "="; i++) {
    acc = (acc << 6) | alphabet.indexOf(input[i]);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      result.push((acc >> bits) & 255);
    }
  }
  return result;
}

function icon(bytes, offset, shape) {
  if (
    !shape ||
    !shape.pixels ||
    !shape.palette ||
    !shape.width ||
    !shape.height
  )
    return false;
  var pixels = decode64(shape.pixels),
    palette = decode64(shape.palette);
  var stride = Math.ceil(shape.width / 2);
  if (pixels.length < stride * shape.height) return false;
  for (var k = 0; k < 256; k++) {
    var x = Math.floor(((k % 16) * shape.width) / 16),
      y = Math.floor((Math.floor(k / 16) * shape.height) / 16);
    var packed = pixels[y * stride + (x >> 1)],
      color = palette[(packed >> (x % 2 ? 0 : 4)) & 15];
    // Map dark ink onto white. Light cutouts and transparent pixels stay black.
    if (color & 192 && (color & 63) !== 63)
      bytes[offset + (k >> 3)] |= 1 << (k % 8);
  }
  // White ink on a transparent ground is also a valid monochrome glyph.
  if (
    !bytes.slice(offset, offset + 32).some(Boolean) &&
    palette.indexOf(255) >= 0
  ) {
    for (var j = 0; j < 256; j++) {
      var sx = Math.floor(((j % 16) * shape.width) / 16),
        sy = Math.floor((Math.floor(j / 16) * shape.height) / 16);
      if (
        palette[(pixels[sy * stride + (sx >> 1)] >> (sx % 2 ? 0 : 4)) & 15] ===
        255
      )
        bytes[offset + (j >> 3)] |= 1 << (j % 8);
    }
  }
  return true;
}

function publish(slot, row, merged, envelope, instanceId) {
  var bytes = [];
  for (var i = 0; i < 95; i++) bytes.push(0);
  bytes[0] = row.kind || 0;
  bytes[1] =
    (merged ? 8 : 0) |
    (row.text ? 4 : 0) |
    (row.before ? 1 : 0) |
    (row.after ? 2 : 0);
  if (envelope) {
    var instances = envelope.instances || [];
    var instance = instanceId
      ? instances.filter(function (v) {
          return v.instanceId === instanceId;
        })[0]
      : instances[0];
    var props = (instance && instance.properties) || {};
    var text = props[row.text] && props[row.text][row.shape];
    if (text) {
      var value = row.shape === "numericValue" ? text.value : text.text;
      if (value !== undefined && value !== null) {
        if (row.category === "weather" && row.text === "temperature" &&
            typeof value === "string") {
          value = value.replace(/^\s*([+−-]?\d+(?:[.,]\d+)?)\s*(?:°\s*[CF]?|[CF])\s*$/i, "$1");
        }
        bytes[2] |= 4;
        // Five complete characters suffice to detect overflow on a
        // four-character line.
        var prefix = String(value).match(
          /(?:[\uD800-\uDBFF][\uDC00-\uDFFF]|[^\uD800-\uDFFF]){1,5}/
        );
        var utf8 = unescape(encodeURIComponent(prefix ? prefix[0] : ""));
        for (i = 0; i < utf8.length; i++) bytes[7 + i] = utf8.charCodeAt(i);
      }
    }
    if (props[row.before] && icon(bytes, 31, props[row.before].icon))
      bytes[2] |= 1;
    if (props[row.after] && icon(bytes, 63, props[row.after].icon))
      bytes[2] |= 2;
    var expiry = Math.floor((envelope.validUntilMs || 0) / 1000);
    for (i = 0; i < 4; i++) bytes[3 + i] = (expiry >>> (8 * i)) & 255;
  }
  pending[slot] = bytes;
  flush();
}

function subscribe(row, data, error, namesOnly) {
  return Pebble.subscribeToSource({
    plugin: row.plugin || undefined,
    category: row.category,
    item: row.item,
    properties: namesOnly
      ? ["name"]
      : [row.text, row.before, row.after].filter(Boolean),
    iconPixelSize:
      !namesOnly && (row.before || row.after) ? { w: 16, h: 16 } : undefined,
    onData: function (env) {
      // The host may fall back to another provider after an uninstall.
      if (row.plugin && env.pluginUuid !== row.plugin) error();
      else data(env);
    },
    onError: error,
  });
}

function clockStyle(value) {
  if (typeof value !== "number" || value !== (value | 0) || value < 0 ||
      (value >> 4) > 2 || (value & 15) > 14) return 0x17;
  // Retired typeface ID 13 falls back to LECO Bold 38 with the saved stroke.
  return (value & 15) === 13 ? (value & 0xf0) | 7 : value;
}

function refresh() {
  config.clockStyle = clockStyle(config.clockStyle);
  delete pending.preview;
  pending.style = [config.clockStyle, 0];
  flush();
  subscriptions.forEach(function (s) {
    s.unsubscribe();
  });
  subscriptions = [];
  config.rows.forEach(function (single, i) {
    var pair = Math.floor(i / 2),
      merged = config.merged[pair] && !(i % 2);
    var row = merged ? config.pairs[pair] : single;
    if (i % 2 && config.merged[pair]) return;
    if (row.kind !== 5 || !Pebble.subscribeToSource)
      return publish(i, row, merged);
    publish(i, row, merged);
    var weatherLocation =
      !row.instance && row.category === "weather" && row.item === "location";
    var instanceId = row.instance,
      latest;
    function update() {
      publish(
        i,
        row,
        merged,
        weatherLocation && !instanceId ? null : latest,
        instanceId
      );
    }
    if (weatherLocation) {
      subscriptions.push(
        subscribe(
          { category: "preferences", item: "weather_location" },
          function (env) {
            var first = (env.instances || [])[0];
            instanceId = first && first.instanceId;
            update();
          },
          function () {
            instanceId = null;
            update();
          },
          true
        )
      );
    }
    subscriptions.push(
      subscribe(
        row,
        function (env) {
          latest = env;
          update();
        },
        function () {
          latest = null;
          update();
        }
      )
    );
  });
}

Pebble.addEventListener("ready", refresh);
Pebble.addEventListener("configmessage", function (event) {
  var msg = event.data;
  if (msg.op === "load")
    event.respond({ config: config, plugins: Pebble.enumeratePlugins() });
  if (msg.op === "previewClock") {
    pending.preview = [clockStyle(msg.style), 1];
    flush();
    event.respond({ queued: true });
  }
  if (msg.op === "save") {
    config = msg.config;
    localStorage.setItem("horizontal", JSON.stringify(config));
    refresh();
    event.respond({ saved: true });
  }
  if (msg.op === "instances") {
    var done = false,
      sub;
    function finish(items) {
      if (done) return;
      done = true;
      event.respond(items);
      setTimeout(function () {
        if (sub) sub.unsubscribe();
      }, 0);
    }
    sub = subscribe(
      msg.source,
      function (env) {
        finish(
          (env.instances || []).map(function (v) {
            var name = v.properties && v.properties.name;
            return [
              v.instanceId,
              name && name.shortText ? name.shortText.text : v.instanceId,
            ];
          })
        );
      },
      function () {
        finish([]);
      },
      true
    );
    setTimeout(function () {
      finish([]);
    }, 5000);
  }
});
