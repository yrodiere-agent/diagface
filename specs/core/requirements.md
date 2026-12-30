# Product requirements

## CORE-001 Diagonal time display

The watchface displays the hours at the upper left and minutes at the lower right. Follow the watch’s 12/24-hour preference and always display two digits for each field. Each clock field occupies two-thirds of the screen width and half the height. The opposite plugin corner occupies the remaining third. Center each digit pair horizontally. Use heavy block numerals with a narrow inter-digit gap. Leave a larger margin at the top and bottom of the screen than at the center seam.

## CORE-002 Plugins

Each user can install Pebble plugins that provide information for the watchface to display. The watchface can display information from plugins without requiring a predefined list of information types.

## CORE-003 Plugin areas and assignment

The watchface defines display areas for plugin information. In the watchface settings, users can choose which installed plugin supplies each area. Settings expose compatible readings by source, instance (such as a city), and property. Text and icon choices default to the same instance.

## CORE-004 Plugin corner layout

Users choose the orientation independently for the upper-right and lower-left corners. The two outer edges of each property corner use the same padding as the clock fields. The edges shared with another field have no added margin. Horizontal provides four stacked rows. Rotate right and Rotate left each provide two columns of sideways text. Rotate right turns the text clockwise so the bottoms of the letters face left. Rotate left turns it counterclockwise so the bottoms face right. Each corner remembers separate horizontal and sideways assignments. Both rotations share the sideways assignments.

## CORE-005 Two-row plugin areas

A plugin item such as the day of the month can display one enlarged reading across two rows in a horizontal corner. Counting from the top, the permitted pairs are rows 1–2 and 3–4.

In either orientation, preserve individual assignments while their slots are combined and restore them when split.

## CORE-006 Text and icons

For each row or column, users can select optional text and optional icons from the same plugin. Icons can appear before the text, after it, or at both ends, relative to the reading direction. A horizontal row containing text allows at most one icon. With both assigned, anchor the icon to its selected edge and the text to the opposite edge, including when either displays a missing-property placeholder. An area can also be empty.

## CORE-007 Text fit

Users can select a reading regardless of its length. The target text capacity is three to four characters horizontally (maximum four) and five to six sideways (maximum six). These maxima apply per line. Fit the text in the space left by the icons using the selected font. When text overflows, show the prefix that fits with an overflow indicator replacing the last visible character.

## CORE-008 Long text across sideways columns

In either rotated orientation, users can assign one plugin reading to both columns. Settings offer the `longText` shape only for this combined layout. The text flows from the first line into the second in reading order. If more text remains after the second line, its last visible character is replaced by the overflow indicator from CORE-007.

## CORE-009 Clock typefaces

Hours and minutes default to built-in LECO Bold 38 with one extra pixel of stroke on either edge. Settings offer every built-in LECO numeral variant and separate stroke adjustment, with a preview before saving. Native, +1 px, and +2 px stroke widths apply to every clock typeface and stay selected when changing typefaces. Additional clock choices are Quartz LCD, Bungee, Black Ops One, Saira Stencil One, Arcade Sans, and Tektur Black. Users can choose a different typeface for either. The selector presents a short list of typefaces suited to clock numerals first and may include additional suitable options.

## CORE-010 Clock colors

On Time 2 the default scheme uses light blue hours and cyan minutes on black. Settings present preset hour and minute color combinations first. A Custom option lets the user choose the hour and minute colors independently.

## CORE-011 Plugin corner appearance

Users can choose one typeface and one foreground color for the upper-right plugin corner and independently choose both for the lower-left plugin corner. These choices apply throughout each corner in every orientation. Use built-in Pebble fonts for property text, with a default that supports weekday and month abbreviations.

## CORE-012 Watchface background

The entire watchface uses a fixed black background with every preset and custom color selection.

## CORE-013 Built-in date and AM/PM fields

Users can assign a three-letter month, a three-letter weekday, or the numeric day of the month independently to a corner display area. Month and weekday abbreviations are uppercase English. Three-letter alphabetic plugin abbreviations also display in uppercase. A separate AM/PM field is also selectable. All four fields use the watch’s local clock and are available with no plugins installed. The day of the month can also use a horizontal row pair as described in CORE-005, with its digits centered and scaled to nearly the full height of the pair.

## CORE-014 First-launch layout

Both plugin corners start in horizontal mode. Counting from the top of each corner, the initial assignments are:

| Row | Upper right | Lower left |
| --- | --- | --- |
| 1 | Current temperature followed by the current weather condition icon | Empty |
| 2 | Built-in three-letter weekday | Built-in three-letter month |
| 3–4 | Both empty | One built-in day-of-month reading spanning both rows |

Display the weather temperature as a number in the provider’s configured unit, without the unit suffix. The weather row uses the preferred Pebble weather provider and the first location in Pebble’s weather settings. Users can change these initial assignments in the watchface settings.

## CORE-015 Missing plugin properties

Display a circled question mark in place of each assigned property that is unavailable or has expired. Keep displaying other available properties in the same area. Intentionally empty components stay blank. If an explicitly chosen provider disappears, retain the assignment and show the placeholder for its missing properties.

## CORE-016 Pebble 2 Duo appearance

On Pebble 2 Duo, the hours, minutes, corner text, and icons appear in white on the fixed black background. Watchface settings for the Duo hide all color controls, including palette presets and custom color pickers.

## CORE-017 Supported watches

The watchface supports only Pebble Time 2 (`emery`) and Pebble 2 Duo (`flint`). Time 2 is the primary target.

## Proposed first release

The first release should deliver the everyday layout in CORE-014 and let a user replace its contents with readings from an installed plugin. A weather-only prototype would exercise the layout but leave the main reason for building diagface untested.

- Ship the diagonal clock, built-in date and AM/PM fields, four horizontal rows per corner, and enlarged horizontal pairs. Support empty rows, short text, numeric values and icons, horizontal overflow, and per-property placeholders.
- Let users discover installed sources, select an instance and its properties, and save horizontal assignments. Start with one tested typeface for the time, one for the corners, and a fixed foreground scheme on black. Target Time 2 and verify the monochrome layout on Duo.
- Follow with independent corner rotation, saved sideways assignments, and two-column long text (CORE-004 and CORE-008). Add typeface choices, preset palettes, custom clock colors, and per-corner styling (CORE-009 through CORE-011) after comparing rendered options.

### First-release acceptance scenario

1. On a fresh install, compare the rendered Time 2 and Duo faces with the CORE-014 layout. Check that the time follows the watch’s clock preference and single-digit hours and minutes have leading zeroes.
2. With two weather locations configured, confirm the first location supplies the temperature and icon. Make one property unavailable and verify that only its position shows the circled question mark.
3. Using the Pebble mobile app and an installed plugin other than the weather provider, assign a compatible reading to an empty row. Confirm it updates on the watch and the assignment survives reopening the face.
4. Select an overlong reading, merge an occupied horizontal pair, then split it. Verify the overflow mark and restoration of both individual assignments. Check that the date fields still work when the phone is disconnected.
