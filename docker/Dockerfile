# syntax=docker/dockerfile:1
ARG BASE_IMAGE=debian:trixie-slim
FROM ${BASE_IMAGE}
ENV DEBIAN_FRONTEND=noninteractive
ENV LANG=en_US.UTF-8

SHELL ["/bin/bash", "-o", "pipefail", "-c"]

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
        build-essential \
        ca-certificates \
        cmake \
        git \
        libusb-1.0-0-dev \
        locales \
        ninja-build \
        pkg-config \
        python3 \
        python3-yaml \
        sudo \
        tzdata \
        usbutils \
        util-linux \
        zsh \
 && sed -i 's/^# *en_US.UTF-8 UTF-8/en_US.UTF-8 UTF-8/' /etc/locale.gen \
 && locale-gen \
 && rm -rf /var/lib/apt/lists/*

ARG UID=1000
ARG GID=1000
ARG USERNAME=dev

RUN if getent passwd ${UID} > /dev/null; then userdel -r "$(getent passwd ${UID} | cut -d: -f1)" 2>/dev/null || true; fi \
 && (groupadd -g ${GID} ${USERNAME} 2>/dev/null || true) \
 && useradd -m -d /home/${USERNAME} -u ${UID} -g ${GID} -s /bin/zsh ${USERNAME} \
 && echo "${USERNAME} ALL=(ALL) NOPASSWD:ALL" > /etc/sudoers.d/${USERNAME} \
 && chmod 0440 /etc/sudoers.d/${USERNAME}

ENV USERNAME=${USERNAME}
ENV BLUEPRINT=/home/${USERNAME}/blueprint.yaml

RUN printf '%s\n' 'eval "$(workspace --print 2>/dev/null)"' >> /etc/bash.bashrc \
 && mkdir -p /etc/zsh \
 && printf '%s\n' \
        'eval "$(workspace --print 2>/dev/null)"' \
        "export HISTFILE=/home/${USERNAME}/.cache/shell/.zsh_history HISTSIZE=100000 SAVEHIST=100000" \
        'setopt SHARE_HISTORY HIST_IGNORE_ALL_DUPS' \
        >> /etc/zsh/zshrc

ARG OMZ_REF=master
ARG OMZ_THEME=robbyrussell
ARG OMZ_PLUGINS="git colored-man-pages"

USER ${USERNAME}
RUN git clone --depth 1 --branch ${OMZ_REF} https://github.com/ohmyzsh/ohmyzsh.git /home/${USERNAME}/.oh-my-zsh \
 && cp /home/${USERNAME}/.oh-my-zsh/templates/zshrc.zsh-template /home/${USERNAME}/.zshrc \
 && sed -i \
        -e "s|^ZSH_THEME=.*|ZSH_THEME=\"${OMZ_THEME}\"|" \
        -e "s|^plugins=.*|plugins=(${OMZ_PLUGINS})|" \
        -e "s|^# zstyle ':omz:update' mode disabled|zstyle ':omz:update' mode disabled|" \
        /home/${USERNAME}/.zshrc \
 && echo 'skip_global_compinit=1' > /home/${USERNAME}/.zshenv
USER root

COPY --chmod=0755 bin/ /usr/local/bin/

WORKDIR /home/${USERNAME}
ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
CMD ["--blueprint", "zsh", "-i"]
