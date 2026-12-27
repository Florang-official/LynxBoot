# Rescue shell

You get here with `c` in the menu, or automatically when something cannot be booted.

| Command | Meaning |
|---|---|
| `ls [path]`, `cd [path]`, `pwd`, `cat file` | browse files |
| `entries`, `boot N`, `boot path [args]` | boot |
| `reload` | read boot.cfg again |
| `set key value` | change a global option |
| `echo`, `echo $?`, `history`, `clear` | basics |
| `reboot`, `halt` | power |

Up/Down browse history, Tab completes names, `a ; b` and `a && b` chain commands.
