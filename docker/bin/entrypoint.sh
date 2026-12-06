#!/usr/bin/env bash
set -euo pipefail

USERNAME=${USERNAME:-dev}
U=$(id -u "${USERNAME}")
G=$(id -g "${USERNAME}")

while read -r target; do
    target=$(printf '%b' "${target}")
    case "${target}" in "/home/${USERNAME}"/*) ;; *) continue ;; esac
    d=${target}
    while [ "${d}" != "/home/${USERNAME}" ] && [ "${d}" != / ]; do
        [ "$(stat -c %u "${d}")" = 0 ] && chown "${U}:${G}" "${d}"
        d=$(dirname "${d}")
    done
done < <(findmnt -rn -o TARGET)

export HOME="/home/${USERNAME}"
as_user() { setpriv --reuid "${U}" --regid "${G}" --init-groups -- "$@"; }

if [ "${1:-}" = "--blueprint" ]; then
    shift
    as_user workspace ${PLEAIDES:-} || echo "entrypoint : blueprint failed (the command starts anyway)" >&2
fi

[ "$#" -gt 0 ] || set -- zsh -i
exec setpriv --reuid "${U}" --regid "${G}" --init-groups -- "$@"
