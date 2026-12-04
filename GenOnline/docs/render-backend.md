# Render backend

Generals Online renders through Direct3D 9Ex by default. The engine still issues Direct3D 8 calls, and a translation layer
linked into the game turns them into Direct3D 9Ex calls. The layer is based on [d3d8to9](https://github.com/crosire/d3d8to9)
(BSD 2-Clause) and lives in `GenOnline/thirdparty/d3d8to9`.

## Settings

Both keys live in the `render` object of `%LOCALAPPDATA%\genonline\settings.client.json`, next to `limit_framerate`,
`fps_limit` and `adaptive_quality`. `backend` is read once at startup, so a change needs a restart. The Display mode of the
Options menu writes `fullscreen_mode` and `display.windowed` and switches the running game between fullscreen, windowed
and borderless windowed without a restart.

| Key | Values | Default | Effect |
| --- | --- | --- | --- |
| `render.backend` | `"d3d9ex"`, `"d3d8"` | `"d3d9ex"` | `d3d9ex` uses the linked translation layer. `d3d8` loads the system `d3d8.dll` as the retail game does. |
| `render.fullscreen_mode` | `"borderless"`, `"exclusive"` | `"borderless"` | `borderless` shows fullscreen as a borderless window over the monitor. `exclusive` switches the display mode. Only the `d3d9ex` backend has borderless, the `d3d8` backend always runs exclusive fullscreen. |

An unknown value falls back to the default and the next save writes the default back. Windowed mode (`-win`) is not affected
by `fullscreen_mode`.

```json
{
  "render": {
    "backend": "d3d9ex",
    "fullscreen_mode": "borderless"
  }
}
```

## Borderless fullscreen

- The window covers the monitor it is on and the display mode does not change, so alt tab does not lose the device.
- The swap chain uses the flip model (`D3DSWAPEFFECT_FLIPEX`) with two back buffers and one queued frame.
- A game resolution below the monitor resolution is stretched to the monitor, and mouse input maps back to game pixels.
- The flip model has no multisampling, so anti aliasing reads back as off in borderless fullscreen.

## Translation layer notes

- Direct3D 9Ex has no managed pool. Managed textures get a device texture and a system memory copy that every lock reads
  and writes, and an unlock copies the changed level to the device. Managed vertex and index buffers become default pool
  buffers.
- Pixel shaders pass to Direct3D 9 unchanged. A shader the Direct3D 9 validator rejects fails to create, and the engine
  falls back to its fixed function path.
- `vs_1_1` vertex shaders get `dcl` instructions from their Direct3D 8 declaration, using the documented register mapping.
- The layer does not use D3DX.
