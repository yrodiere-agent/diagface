#include <pebble.h>
static int minimum(int a, int b) { return a < b ? a : b; }

enum { EMPTY, WEEKDAY, MONTH, DAY, PERIOD, PLUGIN };
enum { BEFORE = 1, AFTER = 2, TEXT = 4, MERGED = 8, ICON_BYTES = 32 };
// Each icon is a 16x16 silhouette. A separate availability bit distinguishes
// missing data from an intentionally transparent icon or empty string.
typedef struct __attribute__((packed)) {
  uint8_t kind, flags, available;
  uint32_t expires;
  char text[24];
  uint8_t icons[2][ICON_BYTES];
} Reading;
static Reading slots[8];
static Window *window;
static Layer *face;
static AppTimer *expiry_timer;

static const struct { const char *key; int height; } clock_fonts[] = {
  {FONT_KEY_LECO_28_LIGHT_NUMBERS, 28},
  {FONT_KEY_LECO_42_NUMBERS, 42},
  {FONT_KEY_LECO_60_NUMBERS_AM_PM, 60},
  {FONT_KEY_LECO_20_BOLD_NUMBERS, 20},
  {FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM, 26},
  {FONT_KEY_LECO_32_BOLD_NUMBERS, 32},
  {FONT_KEY_LECO_36_BOLD_NUMBERS, 36},
  {FONT_KEY_LECO_38_BOLD_NUMBERS, 38},
  {FONT_KEY_LECO_60_BOLD_NUMBERS_AM_PM, 60},
};
enum { STYLE_KEY = 120, DEFAULT_STYLE = 0x17, RETIRED_FONT = 13, TEKTUR_FONT = 14 };
static uint8_t saved_style = DEFAULT_STYLE, current_style = DEFAULT_STYLE;
static AppTimer *preview_timer;

static bool valid_style(int style) {
  return style >= 0 && (style >> 4) <= 2 && (style & 15) <= TEKTUR_FONT;
}

static void restore_style(void *context) {
  preview_timer = NULL;
  current_style = saved_style;
  layer_mark_dirty(face);
}

static void expire(void *context) {
  expiry_timer = NULL;
  layer_mark_dirty(face);
}

// Scale the actual system-font ink. Pebble's bitmap drawing API tiles an
// oversized destination, so sample the native pixels with nearest neighbours.
static uint8_t read_pixel(const uint8_t *row, int x) {
#ifdef PBL_COLOR
  return row[x];
#else
  return (row[x / 8] >> (x % 8)) & 1;
#endif
}

static void stretch_clock(GContext *ctx, GRect box, bool fit_ink) {
  GBitmap *frame = graphics_capture_frame_buffer(ctx);
  if (!frame) return;
  int left = box.size.w, right = -1, top = box.size.h, bottom = -1;
  for (int y = 0; y < box.size.h; y++) {
    uint8_t *row = gbitmap_get_data_row_info(frame, box.origin.y + y).data;
    for (int x = 0; x < box.size.w; x++) {
      if (!(read_pixel(row, box.origin.x + x) & PBL_IF_COLOR_ELSE(0x3f, 1))) continue;
      if (x < left) left = x;
      if (x > right) right = x;
      if (y < top) top = y;
      bottom = y;
    }
  }
  if (!fit_ink) {
    left = top = 0;
    right = box.size.w - 1;
    bottom = box.size.h - 1;
  }
  int w = right - left + 1, h = bottom - top + 1;
  uint8_t *ink = w > 0 && h > 0 ? malloc(w * h) : NULL;
  int stroke = current_style >> 4;
  if (ink) {
    for (int y = 0; y < h; y++) {
      uint8_t *row = gbitmap_get_data_row_info(frame, box.origin.y + top + y).data;
      for (int x = 0; x < w; x++)
        ink[y * w + x] = read_pixel(row, box.origin.x + left + x);
    }
    for (int y = 0; y < box.size.h; y++) {
      uint8_t *row = gbitmap_get_data_row_info(frame, box.origin.y + y).data;
      const uint8_t *source = ink + (y * h / box.size.h) * w;
      for (int x = 0; x < box.size.w; x++) {
        int dest = box.origin.x + x;
        uint8_t pixel = source[x * w / box.size.w];
        // Expand ink horizontally and vertically in final display pixels.
        for (int d = 1; d <= stroke && !(pixel & 0x3f); d++) {
          if (x >= d) pixel |= source[(x - d) * w / box.size.w];
          if (x + d < box.size.w) pixel |= source[(x + d) * w / box.size.w];
          if (y >= d) pixel |= ink[((y - d) * h / box.size.h) * w + x * w / box.size.w];
          if (y + d < box.size.h)
            pixel |= ink[((y + d) * h / box.size.h) * w + x * w / box.size.w];
        }
#ifdef PBL_COLOR
        row[dest] = pixel;
#else
        uint8_t mask = 1 << (dest % 8);
        if (pixel) row[dest / 8] |= mask;
        else row[dest / 8] &= ~mask;
#endif
      }
    }
    free(ink);
  }
  graphics_release_frame_buffer(ctx, frame);
}

// Each typeface has ten 55 x 89 monochrome glyphs, seven bytes per row,
// ordered from zero through nine. Keep the two digit cells fixed for LCD 11.
static bool draw_clock_digits(GContext *ctx, GRect box, int value, unsigned font) {
  enum { WIDTH = 55, HEIGHT = 89, STRIDE = 7 };
  uint8_t glyph[HEIGHT * STRIDE];
  ResHandle resource = resource_get_handle(RESOURCE_ID_CLOCK_DIGITS);
  int cell = box.size.w * WIDTH / 121;
  for (int i = 0; i < 2; i++) {
    int digit = i ? value % 10 : value / 10;
    size_t offset = (font * 10 + digit) * sizeof(glyph);
    if (resource_load_byte_range(resource, offset, glyph, sizeof(glyph)) != sizeof(glyph))
      return false;
    int x0 = box.origin.x + (i ? box.size.w - cell : 0);
    for (int y = 0; y < box.size.h; y++) {
      const uint8_t *row = glyph + y * HEIGHT / box.size.h * STRIDE;
      int start = -1;
      for (int x = 0; x <= cell; x++) {
        int col = x * WIDTH / cell;
        if (x < cell && (row[col / 8] & (0x80 >> (col % 8)))) {
          if (start < 0) start = x;
        } else if (start >= 0) {
          graphics_fill_rect(ctx, GRect(x0 + start, box.origin.y + y, x - start, 1),
                             0, GCornerNone);
          start = -1;
        }
      }
    }
  }
  return true;
}

static void draw_number(GContext *ctx, GRect box, int value, bool clock_field, GColor color) {
  GRect destination = box;
  if (clock_field) {
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_rect(ctx, box, 0, GCornerNone);
  }
  unsigned font = current_style & 15;
  if (font == RETIRED_FONT) font = DEFAULT_STYLE & 15;
  if (clock_field && font >= ARRAY_LENGTH(clock_fonts)) {
    graphics_context_set_fill_color(ctx, color);
    unsigned bitmap_index = font - ARRAY_LENGTH(clock_fonts);
    if (font == TEKTUR_FONT) bitmap_index--;  // Saved IDs keep the retired slot.
    if (draw_clock_digits(ctx, box, value, bitmap_index)) {
      if (current_style >> 4) stretch_clock(ctx, destination, false);
      return;
    }
    font = DEFAULT_STYLE & 15;
  }
  char text[4];
  snprintf(text, sizeof(text), clock_field ? "%02d" : "%d", value);
  const char *key = clock_field ? clock_fonts[font].key
                                : (box.size.h >= 40 ? FONT_KEY_LECO_38_BOLD_NUMBERS
                                                    : FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM);
  int height = clock_field ? clock_fonts[font].height : (box.size.h >= 40 ? 38 : 26);
  box.origin.y += (box.size.h - height) / 2 - 2;
  box.size.h = height + 6;
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(key), box,
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  if (clock_field) stretch_clock(ctx, destination, true);
}

static int width(const char *s, GFont font) {
  return graphics_text_layout_get_content_size(s, font, GRect(0, 0, 500, 100),
                                               GTextOverflowModeWordWrap,
                                               GTextAlignmentLeft)
      .w;
}

static void fit(char *out, const char *s, GFont font, int space) {
  int ends[5] = {0}, n = 0;
  while (*s && n < 4) {
    int len = 1;
    while ((s[len] & 0xc0) == 0x80)
      len++;
    memcpy(out + ends[n], s, len);
    ends[n + 1] = ends[n] + len;
    s += len;
    n++;
  }
  out[ends[n]] = 0;
  if (!*s && width(out, font) <= space)
    return;
  while (n > 0) {
    strcpy(out + ends[--n], "…");
    if (width(out, font) <= space)
      return;
  }
}

static void missing(GContext *ctx, GRect box) {
  GPoint center = grect_center_point(&box);
  graphics_draw_circle(ctx, center, 7);
  graphics_draw_text(ctx, "?", fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(center.x - 6, center.y - 10, 13, 19),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void draw_row(GContext *ctx, GRect box, Reading *r, struct tm *tm,
                     time_t now) {
  static const char *days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  static const char *months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                 "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  if (!r->kind)
    return;
  int flags = r->kind == PLUGIN ? r->flags : TEXT;
  int avail = r->expires && (uint32_t)now >= r->expires ? 0 : r->available;
  int icon_size = minimum(16, box.size.h);
  for (int side = 0; side < 2; side++) {
    int bit = 1 << side;
    if (!(flags & bit))
      continue;
    int x = box.origin.x + (side ? box.size.w - icon_size : 0);
    int y = box.origin.y + (box.size.h - icon_size) / 2;
    if (avail & bit) {
      for (int j = 0; j < icon_size; j++)
        for (int i = 0; i < icon_size; i++) {
          int k = j * 16 / icon_size * 16 + i * 16 / icon_size;
          if (r->icons[side][k / 8] & (1 << (k % 8)))
            graphics_draw_pixel(ctx, GPoint(x + i, y + j));
        }
    } else
      missing(ctx, GRect(x, y, icon_size, icon_size));
    box.size.w -= icon_size + 1;
    if (!side)
      box.origin.x += icon_size + 1;
  }
  if (!(flags & TEXT))
    return;
  if (r->kind == PLUGIN && !(avail & TEXT)) {
    if (flags & (BEFORE | AFTER)) {
      if (flags & BEFORE)
        box.origin.x += box.size.w - icon_size;
      box.size.w = icon_size;
    }
    missing(ctx, box);
    return;
  }
  if (r->kind == DAY && (r->flags & MERGED)) {
    draw_number(ctx, box, tm->tm_mday, false, GColorWhite);
    return;
  }
  char day[4], fitted[32] = {0};
  snprintf(day, sizeof(day), "%d", tm->tm_mday);
  const char *values[] = {"",
                          days[tm->tm_wday],
                          months[tm->tm_mon],
                          day,
                          tm->tm_hour < 12 ? "AM" : "PM",
                          r->text};
  int height = box.size.h >= 36 ? 28 : box.size.h >= 21 ? 24 : 18;
  if ((r->kind == WEEKDAY || r->kind == MONTH) && box.size.h >= 21)
    height = 28;
  GFont font = fonts_get_system_font(height == 28   ? FONT_KEY_GOTHIC_28_BOLD
                                     : height == 24 ? FONT_KEY_GOTHIC_24_BOLD
                                                    : FONT_KEY_GOTHIC_18_BOLD);
  if (height == 24 && (flags & (BEFORE | AFTER)) &&
      width(values[r->kind], font) > box.size.w) {
    font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
    height = 18;
  }
  if (height == 18 && (flags & (BEFORE | AFTER)) &&
      width(values[r->kind], font) > box.size.w) {
    font = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    height = 14;
  }
  fit(fitted, values[r->kind], font, box.size.w);
  if (r->kind == PLUGIN && strlen(r->text) == 3 &&
      strspn(r->text, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") == 3) {
    char abbreviation[4];
    for (int i = 0; i < 3; i++)
      abbreviation[i] = r->text[i] >= 'a' ? r->text[i] - 'a' + 'A' : r->text[i];
    abbreviation[3] = 0;
    fit(fitted, abbreviation, font, box.size.w);
  }
  box.origin.y += (box.size.h - height) / 2 - 3;
  box.size.h = height + 6;
  GTextAlignment alignment = GTextAlignmentCenter;
  if (flags & AFTER) alignment = GTextAlignmentLeft;
  if (flags & BEFORE) alignment = GTextAlignmentRight;
  graphics_draw_text(ctx, fitted, font, box, GTextOverflowModeWordWrap, alignment, NULL);
}

static void render(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
#ifdef PBL_ROUND
  b = grect_inset(b, GEdgeInsets(b.size.h / 7, b.size.w / 7));
#endif
  int clock_width = (2 * b.size.w + 1) / 3;
  int corner_width = b.size.w - clock_width;
  int h = b.size.h / 2;
  time_t now = time(NULL);
  // The minute tick handles distant deadlines. Wake once for a reading
  // that expires between now and the next tick.
  if (expiry_timer) {
    app_timer_cancel(expiry_timer);
    expiry_timer = NULL;
  }
  uint32_t next = 61;
  for (int i = 0; i < 8; i++) {
    if (slots[i].expires > (uint32_t)now) {
      uint32_t delay = slots[i].expires - (uint32_t)now;
      if (delay < next)
        next = delay;
    }
  }
  if (next <= 60)
    expiry_timer = app_timer_register(next * 1000, expire, NULL);
  struct tm *tm = localtime(&now);
  int hour = tm->tm_hour;
  if (!clock_is_24h_style())
    hour = (hour + 11) % 12 + 1;
  int pad_x = clock_width / 20;
  int outer_y = b.size.h / 12;
  int seam_y = b.size.h / 36;
  int ink_width = clock_width - 2 * pad_x;
  int ink_height = h - outer_y - seam_y;
  GRect number = GRect(b.origin.x + pad_x,
                       b.origin.y + outer_y,
                       ink_width, ink_height);
  draw_number(ctx, number, hour, true, PBL_IF_COLOR_ELSE(GColorPictonBlue, GColorWhite));
  number.origin.x += corner_width;
  number.origin.y = b.origin.y + h + seam_y;
  draw_number(ctx, number, tm->tm_min, true, PBL_IF_COLOR_ELSE(GColorCyan, GColorWhite));
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_text_color(ctx, GColorWhite);
  for (int i = 0; i < 8; i++) {
    int row = i % 4, span = 1 + (!(row % 2) && (slots[i].flags & MERGED));
    int x = b.origin.x + (i < 4 ? clock_width : pad_x);
    int y = b.origin.y + (i < 4 ? outer_y : h + seam_y);
    int rows_height = ink_height;
    int top = row * rows_height / 4;
    int bottom = (row + span) * rows_height / 4;
    draw_row(ctx, GRect(x, y + top, corner_width - pad_x, bottom - top),
             &slots[i], tm, now);
    i += span - 1;
  }
}

static void receive(DictionaryIterator *it, void *context) {
  Tuple *style = dict_find(it, MESSAGE_KEY_ClockStyle);
  if (style && style->type == TUPLE_BYTE_ARRAY && style->length == 2) {
    uint8_t bytes[2];
    memcpy(bytes, style->value, sizeof(bytes));
    int value = bytes[0];
    bool preview = bytes[1] != 0;
    if (!valid_style(value)) return;
    if (preview_timer) app_timer_cancel(preview_timer);
    preview_timer = NULL;
    current_style = value;
    if (preview) {
      preview_timer = app_timer_register(30000, restore_style, NULL);
      if (!preview_timer) current_style = saved_style;
    } else if (saved_style != value) {
      saved_style = value;
      persist_write_int(STYLE_KEY, value);
    }
    layer_mark_dirty(face);
    return;
  }
  Tuple *slot = dict_find(it, MESSAGE_KEY_Slot),
        *data = dict_find(it, MESSAGE_KEY_Reading);
  if (!slot || slot->value->uint8 >= 8 || !data ||
      data->length != sizeof(Reading))
    return;
  int i = slot->value->uint8;
  Reading *r = (Reading *)data->value->data;
  if (r->kind > PLUGIN || r->text[sizeof(r->text) - 1])
    return;
  if (memcmp(&slots[i], r, sizeof(*r))) {
    slots[i] = *r;
    persist_write_data(100 + i, r, sizeof(*r));
    layer_mark_dirty(face);
  }
}

static void tick(struct tm *tm, TimeUnits units) { layer_mark_dirty(face); }
int main(void) {
  if (persist_exists(STYLE_KEY) && valid_style(persist_read_int(STYLE_KEY)))
    current_style = saved_style = persist_read_int(STYLE_KEY);
  slots[0] = (Reading){.kind = PLUGIN, .flags = TEXT | AFTER};
  slots[1].kind = WEEKDAY;
  slots[5].kind = MONTH;
  slots[6] = (Reading){.kind = DAY, .flags = MERGED};
  for (int i = 0; i < 8; i++)
    if (persist_get_size(100 + i) == sizeof(Reading))
      persist_read_data(100 + i, &slots[i], sizeof(Reading));
  window = window_create();
  window_set_background_color(window, GColorBlack);
  Layer *root = window_get_root_layer(window);
  face = layer_create(layer_get_bounds(root));
  layer_set_update_proc(face, render);
  layer_add_child(root, face);
  window_stack_push(window, false);
  tick_timer_service_subscribe(MINUTE_UNIT, tick);
  app_message_register_inbox_received(receive);
  app_message_open(128, 32);
  app_event_loop();
  if (preview_timer) app_timer_cancel(preview_timer);
  if (expiry_timer)
    app_timer_cancel(expiry_timer);
  tick_timer_service_unsubscribe();
  layer_destroy(face);
  window_destroy(window);
}
