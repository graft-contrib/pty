# pty

English | [简体中文](README.zh-CN.md)

POSIX pseudo-terminal, session runner, ANSI/OSC terminal buffer, and terminal multiplexer remote argv builders for MoonBit native. Pure MoonBit consumers get a strict native core, while Graft users can layer compile-time handle capabilities, bounded buffers, and ambient budgets via `pty/typed`.

## Contents

- [Install](#install)
- [Packages](#packages)
- [Usage](#usage)
  - [Typed Sessions](#typed-sessions)
  - [Terminal Buffer](#terminal-buffer)
  - [Remote Builders](#remote-builders)
- [Pure MoonBit](#pure-moonbit)

## Install

```bash
graft add graft-contrib/pty
```

For pure MoonBit projects without Graft:

```bash
moon add graft-contrib/pty
```

## Packages

| Package | Purpose |
| --- | --- |
| `graft-contrib/pty` | Pure MoonBit native POSIX `Pty`, `PtySession`, `TerminalBuffer`, `WinSize`, `TermiosConfig`, and remote command builders. |
| `graft-contrib/pty/typed` | Graft phantom capability handles (`MasterFd`/`SlaveFd`, `Open`/`Closed`), bounded `PtyBuf[N]`, config patching, and `using`/`given` budgets. |

## Usage

### Typed Sessions

Thread a `SessionBudget` through `using`/`given` to spawn and drain a session, or operate on capability-gated `TypedPty` handles:

```gmbt
given budget : @typed.SessionBudget = {
  cols: 96,
  rows: 28,
  max_lines: 128,
  poll_timeout_ms: 50,
  read_chunk: 512,
  max_polls: 60,
}

let sess = @typed.spawn_session_configured(
  ["/bin/sh", "-c", "printf '\\033]0;build\\007DONE\\n'"],
)
defer sess.close()

let #(matched~, lines~, title~, exit_code~) = @typed.drain_until_line(
  sess,
  "DONE",
)
// matched == true, title == "build", lines == ["DONE"]
ignore(exit_code)
```

Resize and patch terminal dimensions on an `Open` `MasterFd` handle, then transition it to `Closed`:

```gmbt
let master = @typed.TypedPty::spawn_master(
  ["/bin/sh", "-c", "sleep 30"],
  cols=80,
  rows=24,
)
let resized = @typed.apply_winsize_patch(
  master,
  master.winsize(),
  #(cols = Some(132), rows = Some(40), xpixel = None, ypixel = None),
)
// resized == WinSize::new(132, 40)
ignore(resized)

let closed = master.into_closed()
// closed : TypedPty[MasterFd, Closed] — read/write/resize rejected at compile time
ignore(closed)
```

### Terminal Buffer

Feed raw VT/ANSI output into `TerminalBuffer` to extract plain lines and OSC window titles, and map control keys to ASCII bytes:

```mbt nocheck
let buf = @pty.TerminalBuffer::new(max_lines=10)
let (lines, title) = buf.feed_text(
  "\u001b]0;shell\u0007\u001b[32mok\u001b[0m\n",
)
// title == Some("shell"), lines == ["ok"]

let ctrl_c = @pty.ctrl_byte('c') // Some(b'\x03')
let raw = @pty.TermiosConfig::raw()
let cooked = @pty.TermiosConfig::cooked()
ignore((ctrl_c, raw, cooked))
```

### Remote Builders

Build command vectors for `tmux`, `zellij`, `kitty`, and `wezterm` remote control:

```mbt nocheck
let send_argv = @pty.build_send_text_argv(@pty.Tmux, "ls", target="%1")
// ["tmux", "send-keys", "-t", "%1", "-l", "ls"]

let split_argv = @pty.build_split_pane_argv(@pty.Kitty, vertical=true)
ignore((send_argv, split_argv))
```

## Pure MoonBit

`graft-contrib/pty` enforces `mbt_compat = "strict"` and works directly in standard MoonBit native projects:

```mbt nocheck
let sess = @pty.PtySession::spawn(
  ["/bin/sh", "-c", "printf 'ready\\n'"],
  cols=80,
  rows=24,
)
defer sess.close()

let events = sess.poll_events(timeout_ms=100)
let ws = @pty.WinSize::new(100, 30)
ws.validate()
sess.resize(ws.cols, ws.rows)
ignore(events)
```
