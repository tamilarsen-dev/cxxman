# Using cxxman from an editor

cxxman reads nothing from the editor: each recipe below runs it with the
word under the cursor and shows what it prints. When stdout is not a
terminal, cxxman prints plain text (no color, no pager), so the output
can go straight into an editor buffer. Editor plugins that want
structure should use `--json` instead (`docs/JSON.md`).

The examples use `--page`; drop it to get the card, or use
`-S returns,throws` for single sections (PLAN §3.6).

## Vim and Neovim: `K`

`K` runs `keywordprg` with the word under the cursor:

```vim
" ~/.vim/after/ftplugin/cpp.vim  (Neovim: ~/.config/nvim/after/ftplugin/cpp.vim)
setlocal keywordprg=cxxman\ --page
```

`K` on `sort` shows the page of `std::sort`. Vim runs the command in the
terminal, so the built-in pager is used for long pages (`q` returns).
The word stops at `::`, so `K` on `erase` in `v.erase(it)` shows the
index entry for `erase` with an `also:` line naming `vector::erase`;
select `vector::erase` and press `K` in visual mode to get the member.

## Emacs

```elisp
(defun cxxman-at-point (name)
  "Show the cxxman page of NAME (default: the symbol at point)."
  (interactive
   (list (read-string "cxxman: " (thing-at-point 'symbol t))))
  (shell-command (concat "cxxman --page " (shell-quote-argument name))
                 "*cxxman*"))

(with-eval-after-load 'cc-mode
  (define-key c++-mode-map (kbd "C-c d") #'cxxman-at-point))
```

`C-c d` asks for a name (the symbol at point is the default) and shows
the page in the `*cxxman*` buffer.

## VS Code: a task

Add to `.vscode/tasks.json`, select a name, and run the task
(`Terminal: Run Task` → `cxxman`, or bind it to a key):

```json
{
  "version": "2.0.0",
  "tasks": [
    {
      "label": "cxxman",
      "type": "process",
      "command": "cxxman",
      "args": ["--page", "--pager", "never", "${selectedText}"],
      "presentation": { "reveal": "always", "panel": "dedicated" },
      "problemMatcher": []
    }
  ]
}
```

The task terminal is a terminal, so `--pager never` keeps the whole page
scrollable instead of opening the built-in pager.

## Shell completion

```sh
eval "$(cxxman --completions bash)"          # bash
eval "$(cxxman --completions zsh)"           # zsh, after compinit
cxxman --completions fish | source           # fish
cxxman --completions powershell | Out-String | Invoke-Expression  # PowerShell
```

They complete names (`vector::` → its members), options, and the values
of `--theme`, `--std`, `--view` and `-S`.
