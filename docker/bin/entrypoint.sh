#!/usr/bin/env bash
set -euo pipefail

USERNAME=${USERNAME:-dev}
COMMAND=${COMMAND:-workspace}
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

[ -d "/home/${USERNAME}/.cache/shell" ] && chown -R "${U}:${G}" "/home/${USERNAME}/.cache/shell"

shopt -s nullglob
for gid in $(stat -c %g /dev/dri/card* /dev/dri/renderD* 2>/dev/null | sort -u); do
    name=$(getent group "${gid}" | cut -d: -f1 || true)
    if [ -z "${name}" ]; then
        name="dri${gid}"
        groupadd -g "${gid}" "${name}"
    fi
    usermod -aG "${name}" "${USERNAME}"
done
shopt -u nullglob

export HOME="/home/${USERNAME}"
as_user() { setpriv --reuid "${U}" --regid "${G}" --init-groups -- "$@"; }

if [ "${1:-}" = "--blueprint" ]; then
    shift
    as_user "${COMMAND}" build || echo "entrypoint : ${COMMAND} failed (the command starts anyway)" >&2
fi

if [ "${MPS:-0}" = 1 ]; then
    as_user sh -c 'mkdir -p /tmp/nvidia-mps-log && CUDA_MPS_LOG_DIRECTORY=/tmp/nvidia-mps-log nvidia-cuda-mps-control -d' \
        || echo "entrypoint : the MPS daemon did not start" >&2
fi

[ "$#" -gt 0 ] || set -- zsh -i
exec setpriv --reuid "${U}" --regid "${G}" --init-groups -- "$@"
