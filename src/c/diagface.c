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

static void expire(void *context) {
  expiry_timer = NULL;
  layer_mark_dirty(face);
}

static const uint8_t digits[][5] = {
    {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7},
    {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1},
    {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};

static void draw_number(GContext *ctx, GRect box, int value, GColor color) {
  int unit = minimum((box.size.w - 4) / 7, (box.size.h - 4) / 5);
  int x = box.origin.x + (box.size.w - 7 * unit) / 2;
  int y = box.origin.y + (box.size.h - 5 * unit) / 2;
  graphics_context_set_fill_color(ctx, color);
  for (int n = 0; n < 2; n++) {
    int digit = n ? value % 10 : value / 10;
    for (int r = 0; r < 5; r++)
      for (int c = 0; c < 3; c++)
        if (digits[digit][r] & (4 >> c))
          graphics_fill_rect(
              ctx, GRect(x + (4 * n + c) * unit, y + r * unit, unit, unit), 0,
              GCornerNone);
  }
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
  static const char *days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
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
    missing(ctx, box);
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
  int height = box.size.h >= 36 ? 28 : box.size.h >= 25 ? 24 : 18;
  GFont font = fonts_get_system_font(height == 28   ? FONT_KEY_GOTHIC_28_BOLD
                                     : height == 24 ? FONT_KEY_GOTHIC_24_BOLD
                                                    : FONT_KEY_GOTHIC_18_BOLD);
  fit(fitted, values[r->kind], font, box.size.w);
  box.origin.y += (box.size.h - height) / 2 - 3;
  box.size.h = height + 6;
  graphics_draw_text(ctx, fitted, font, box, GTextOverflowModeWordWrap,
                     GTextAlignmentCenter, NULL);
}

static void render(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
#ifdef PBL_ROUND
  b = grect_inset(b, GEdgeInsets(b.size.h / 7, b.size.w / 7));
#endif
  int w = b.size.w / 2, h = b.size.h / 2;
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
  draw_number(ctx, GRect(b.origin.x, b.origin.y, w, h), hour, GColorWhite);
  draw_number(ctx, GRect(b.origin.x + w, b.origin.y + h, w, h), tm->tm_min,
              PBL_IF_COLOR_ELSE(GColorCyan, GColorWhite));
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_text_color(ctx, GColorWhite);
  for (int i = 0; i < 8; i++) {
    int row = i % 4, span = 1 + (!(row % 2) && (slots[i].flags & MERGED));
    int y = b.origin.y + (i >= 4 ? h : 0);
    draw_row(ctx,
             GRect(b.origin.x + (i < 4 ? w : 0) + 2, y + row * h / 4, w - 4,
                   (row + span) * h / 4 - row * h / 4),
             &slots[i], tm, now);
    i += span - 1;
  }
}

static void receive(DictionaryIterator *it, void *context) {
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
  if (expiry_timer)
    app_timer_cancel(expiry_timer);
  tick_timer_service_unsubscribe();
  layer_destroy(face);
  window_destroy(window);
}
