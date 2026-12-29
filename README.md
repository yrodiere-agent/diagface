# diagface

diagface is a planned plugin-extensible Pebble watchface inspired by Blockface’s diagonal layout. The hours sit at the upper left and the minutes at the lower right. Plugins are the intended way to extend the face, so expect fewer built-in settings. For the original experience, use Blockface.

The current C source is the SDK starter. The clock layout and plugin support are still to be implemented.

## Development

Pebble Time 2 (2026), called `emery` in the Pebble SDK, is the primary target. Both the build and CI include the other watches listed in [package.json](package.json) on a best-effort basis.

```sh
pebble build
pebble install --emulator emery --vnc
```

See the [verification skill](.agents/skills/pebble-verify/SKILL.md) for logs, screenshots and interaction checks, and the [Pebble SDK documentation](https://developer.repebble.com/) for the C API.

## Contributing

This is a hobby project. Issues and pull requests are welcome, though replies and reviews may take time. Feel free to fork it and take it in your own direction.

Licensed under the [Apache License, Version 2.0](LICENSE).
