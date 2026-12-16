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
- A window that is minimized, or without focus for a second, presents through a composed swap chain instead, so a
  variable refresh rate monitor does not run the desktop at the frame rate of the game. Focus brings the flip model back.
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
- The Brightness ramp never reaches the hardware. Windows drops a hardware gamma ramp for a windowed swap chain and for
  exclusive fullscreen that runs through the compositor, so the layer draws the ramp over the back buffer with a pixel
  shader before each present, in every display mode including Windowed. Only the game picture changes, never the
  desktop. The layer reports fullscreen gamma support to the engine so the engine never sets the gamma ramp of the
  desktop instead. It needs pixel shader 2.0. The `d3d8` backend keeps the retail behaviour.
- `SetLOD` on a managed texture creates its device copy again without the skipped top levels, so a lower texture quality
  saves video memory as the Direct3D 8 managed pool did. The system memory copy keeps every level.
- A lock that fails hands out scratch memory with the error, because the engine writes through the lock pointer without
  checking the result.

## Failures

- When the D3D9Ex device cannot be created, or the Direct3D 9 runtime is missing, the game falls back to the system
  `d3d8.dll` for that session and logs why. The fallback is not saved, so the next start tries D3D9Ex again.
- A removed or hung device cannot be reset. The game stops rendering, shows a message and quits.

## Release log

Lines that start with `[RENDER]` in `%LOCALAPPDATA%\genonline\logs\genonline_zerohour.log` (or `genonline_generals.log`):

- At device creation: the backend, whether it fell back, the adapter, driver and version, vendor and device id, the
  texture memory the device reports, the swap effect, and for D3D9Ex the dedicated and shared memory from DXGI.
- Every failed device creation or reset, texture or buffer creation, lock, surface upload and copy, with the HRESULT,
  format, pool asked for and pool used, usage, size and levels.
- Every texture that shows the missing texture instead, by name.

Repeated failures of one kind are logged for the first 32 and then every 256th.
