name = "graft-contrib/pty"

version = "0.2.0"

readme = "README.mbt.md"

repository = "https://github.com/graft-contrib/pty"

license = "Apache-2.0"

keywords = [ "graft", "pty", "terminal", "ansi", "tmux", "zellij", "linux" ]

description = "POSIX pseudo-terminal and ANSI terminal buffer"

preferred_target = "native"

import {
  "graft-contrib/unix@0.2.0",
  "graft-lang/x@0.2.0",
}
