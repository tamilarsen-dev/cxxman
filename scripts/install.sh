#!/bin/sh
# Installs cxxman from a release archive (PLAN section 11.4): the binary goes to
# $PREFIX/bin (default ~/.local/bin) and uninstall.sh to
# $PREFIX/share/cxxman. Safe to run again (it updates in place).
set -eu

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ ! -f "$here/cxxman" ] || [ ! -f "$here/uninstall.sh" ]; then
    echo "install.sh: cxxman and uninstall.sh must be next to install.sh; extract the whole archive first" >&2
    exit 1
fi

prefix=${PREFIX:-"$HOME/.local"}
bin="$prefix/bin"
share="$prefix/share/cxxman"
mkdir -p "$bin" "$share"

# Copy, then rename over the old binary in one step (a running cxxman keeps working).
tmp="$bin/.cxxman.install.$$"
cp "$here/cxxman" "$tmp"
chmod 755 "$tmp"
mv -f "$tmp" "$bin/cxxman"
cp "$here/uninstall.sh" "$share/uninstall.sh"
chmod 755 "$share/uninstall.sh"

# v0.3's install.sh put a generic uninstall.sh in ~/.local/bin; remove it
# only when it is that script.
old="$HOME/.local/bin/uninstall.sh"
if [ -f "$old" ] && grep -q "The local documentation database was kept." "$old" 2>/dev/null; then
    rm -f "$old"
fi

echo "installed $("$bin/cxxman" --version) to $bin/cxxman"
case ":$PATH:" in
    *":$bin:"*) ;;
    *)
        echo
        echo "warning: $bin is not on your PATH. Add this line to your shell's startup file:"
        echo "  export PATH=\"$bin:\$PATH\""
        ;;
esac
echo
echo "Shell completion (add to your shell's startup file):"
echo "  bash: eval \"\$(cxxman --completions bash)\""
echo "  zsh:  eval \"\$(cxxman --completions zsh)\"   (after compinit)"
echo "  fish: cxxman --completions fish | source"
echo
echo "To remove cxxman: sh \"$share/uninstall.sh\""
