# pty

[English](README.md) | 简体中文

面向 MoonBit native 的 POSIX 伪终端（PTY）、会话运行器、ANSI/OSC 终端缓冲区及终端复用器远程控制参数构建库。纯 MoonBit 项目可直接使用严格兼容的 native 核心包，Graft 用户还可通过 `pty/typed` 获得编译期 handle 能力校验、定界缓冲区和上下文预算透传。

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

不使用 Graft 的纯 MoonBit 项目可直接安装：

```bash
moon add graft-contrib/pty
```

## Packages

| Package | Purpose |
| --- | --- |
| `graft-contrib/pty` | 纯 MoonBit native POSIX `Pty`、`PtySession`、`TerminalBuffer`、`WinSize`、`TermiosConfig` 及远程命令构建器。 |
| `graft-contrib/pty/typed` | Graft phantom 能力 handle（`MasterFd`/`SlaveFd`、`Open`/`Closed`）、定界 `PtyBuf[N]`、配置 patch 与 `using`/`given` 预算透传。 |

## Usage

### Typed Sessions

通过 `using`/`given` 注入 `SessionBudget` 启动并读取会话，或使用带编译期能力约束的 `TypedPty` handle：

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

在 `Open` 状态的 `MasterFd` 上调整或 patch 窗口尺寸，并在关闭后切换为 `Closed` 状态：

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
// closed : TypedPty[MasterFd, Closed] — 读写与 resize 在编译期被禁止
ignore(closed)
```

### Terminal Buffer

将原始 VT/ANSI 输出送入 `TerminalBuffer` 提取纯文本行与 OSC 窗口标题，并把控制键映射为 ASCII 字节：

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

构建 `tmux`、`zellij`、`kitty` 与 `wezterm` 的远程控制参数列表：

```mbt nocheck
let send_argv = @pty.build_send_text_argv(@pty.Tmux, "ls", target="%1")
// ["tmux", "send-keys", "-t", "%1", "-l", "ls"]

let split_argv = @pty.build_split_pane_argv(@pty.Kitty, vertical=true)
ignore((send_argv, split_argv))
```

## Pure MoonBit

`graft-contrib/pty` 启用了 `mbt_compat = "strict"`，可在标准 MoonBit native 项目中直接使用：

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
