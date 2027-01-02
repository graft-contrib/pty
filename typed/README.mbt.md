# pty/typed

Graft capability-typed layer over `graft-contrib/pty`.

## Features

- Phantom role (`MasterFd`, `SlaveFd`) and lifecycle (`Open`, `Closed`) markers guarding read, write, poll, signal, termios, and resize operations at compile time.
- Compile-time bounded `PtyBuf[N]` (`1 <= N <= 65536`) with static capacity inspection.
- Structural inspection, validation, and patching (`patch_term_config`, `apply_winsize_patch`, `apply_termios_patch`) for `WinSize`, `TermiosConfig`, and user structs.
- Ambient `using`/`given` threading for `SessionBudget`, `WinSize`, and `TermiosConfig`.

## Usage

```gmbt
let buf : @typed.PtyBuf[64] = @typed.pty_buf[64]()
let cap = buf.capacity() // 64

let patched = @typed.patch_term_config(
  @pty.WinSize::new(80, 24),
  #(cols = Some(132), rows = Some(43), xpixel = None, ypixel = None),
)
// patched == @pty.WinSize::new(132, 43)

given budget : @typed.SessionBudget = @typed.SessionBudget::default()
let master = @typed.spawn_configured(["/bin/sh", "-c", "printf 'ok\\n'"])
let data = @typed.read_configured(master)
let closed = master.into_closed()
ignore((cap, patched, data, closed))
```
