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
        curl \
        git \
        libusb-1.0-0-dev \
        locales \
        ninja-build \
        pkg-config \
        python3 \
        python3-pip \
        python3-venv \
        python3-yaml \
        sudo \
        tzdata \
        usbutils \
        util-linux \
        zsh \
 && sed -i 's/^# *en_US.UTF-8 UTF-8/en_US.UTF-8 UTF-8/' /etc/locale.gen \
 && locale-gen \
 && rm -rf /var/lib/apt/lists/*

COPY apt.txt /tmp/apt.txt
RUN pkgs=$(grep -vE '^\s*(#|$)' /tmp/apt.txt || true) \
 && if [ -n "${pkgs}" ]; then \
        apt-get update \
     && apt-get install -y --no-install-recommends ${pkgs} \
     && rm -rf /var/lib/apt/lists/*; \
    fi \
 && rm -f /tmp/apt.txt

ARG VIRTUALENV_VERSION=21.3.0
ARG VIRTUALENVWRAPPER_VERSION=6.1.1

RUN pip install --no-cache-dir --break-system-packages \
        virtualenv==${VIRTUALENV_VERSION} \
        virtualenvwrapper==${VIRTUALENVWRAPPER_VERSION}

ARG ROS_DISTRO=lyrical
ARG ROS_INSTALL=auto
ARG ROS_META=ros-${ROS_DISTRO}-ros-base
ARG ROS_APT_SOURCE_VERSION=1.3.0
ARG ROS_CODENAME=
ARG ROS_SOURCE_TARGET=ros_base
ARG ROS_SKIP_KEYS="fastcdr rti-connext-dds-7.7.0 urdfdom_headers"
RUN . /etc/os-release; \
    MODE="${ROS_INSTALL}"; \
    if [ "${MODE}" = auto ]; then \
        if [ "${ID}" = ubuntu ]; then MODE=apt; else MODE=source; fi; \
    fi; \
    echo "ROS install mode: ${MODE} (${ID} ${VERSION_CODENAME})"; \
    if [ "${MODE}" = apt ]; then \
        CODENAME="${ROS_CODENAME:-${UBUNTU_CODENAME:-${VERSION_CODENAME}}}"; \
        URL="https://github.com/ros-infrastructure/ros-apt-source/releases/download/${ROS_APT_SOURCE_VERSION}/ros2-apt-source_${ROS_APT_SOURCE_VERSION}.${CODENAME}_all.deb"; \
        curl -fsSL -o /tmp/ros2-apt-source.deb "${URL}" \
     && apt-get update \
     && apt-get install -y --no-install-recommends /tmp/ros2-apt-source.deb \
     && rm /tmp/ros2-apt-source.deb \
     && apt-get update \
     && apt-get install -y --no-install-recommends \
            ${ROS_META} \
            ros-dev-tools \
     && (rosdep init || true) \
     && rm -rf /var/lib/apt/lists/*; \
    elif [ "${MODE}" = source ]; then \
        pip install --no-cache-dir --break-system-packages \
            colcon-common-extensions \
            rosdep \
            vcstool \
     && mkdir -p /tmp/ros2_ws/src \
     && cd /tmp/ros2_ws \
     && curl -fsSL -o ros2.repos "https://raw.githubusercontent.com/ros2/ros2/${ROS_DISTRO}/ros2.repos" \
     && vcs import --shallow --input ros2.repos src \
     && apt-get update \
     && (rosdep init || true) \
     && rosdep update --rosdistro "${ROS_DISTRO}" \
     && rosdep install -y --rosdistro "${ROS_DISTRO}" --ignore-src \
            --from-paths $(colcon list --paths-only --packages-up-to ${ROS_SOURCE_TARGET}) \
            --skip-keys "${ROS_SKIP_KEYS}" \
     && colcon build \
            --merge-install \
            --install-base "/opt/ros/${ROS_DISTRO}" \
            --packages-up-to ${ROS_SOURCE_TARGET} \
            --event-handlers console_cohesion+ \
            --cmake-args -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
     && cd / \
     && rm -rf /tmp/ros2_ws /var/lib/apt/lists/*; \
    else \
        echo "unknown ROS_INSTALL=${MODE}" >&2; exit 1; \
    fi

ARG UID=1000
ARG GID=1000
ARG USERNAME=dev
ARG COMMAND=workspace

RUN if getent passwd ${UID} > /dev/null; then userdel -r "$(getent passwd ${UID} | cut -d: -f1)" 2>/dev/null || true; fi \
 && (groupadd -g ${GID} ${USERNAME} 2>/dev/null || true) \
 && useradd -m -d /home/${USERNAME} -u ${UID} -g ${GID} -s /bin/zsh ${USERNAME} \
 && echo "${USERNAME} ALL=(ALL) NOPASSWD:ALL" > /etc/sudoers.d/${USERNAME} \
 && chmod 0440 /etc/sudoers.d/${USERNAME}

ENV ROS_DISTRO=${ROS_DISTRO}
ENV USERNAME=${USERNAME}
ENV COMMAND=${COMMAND}
ENV BLUEPRINT=/home/${USERNAME}/blueprint.yaml
ENV PIP_CACHE_DIR=/home/${USERNAME}/.cache/pip
ENV PIP_DISABLE_PIP_VERSION_CHECK=1
ENV VIRTUALENVWRAPPER_PYTHON=/usr/bin/python3
ENV WORKON_HOME=/home/${USERNAME}/.virtualenvs

RUN printf '%s\n' "eval \"\$(${COMMAND} print 2>/dev/null)\"" >> /etc/bash.bashrc \
 && mkdir -p /etc/zsh \
 && printf '%s\n' \
        "eval \"\$(${COMMAND} print 2>/dev/null)\"" \
        "[ \"\$(id -u)\" = 0 ] || export HISTFILE=/home/${USERNAME}/.cache/shell/.zsh_history HISTSIZE=100000 SAVEHIST=100000" \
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
RUN if [ "${COMMAND}" != workspace ]; then mv /usr/local/bin/workspace "/usr/local/bin/${COMMAND}"; fi

WORKDIR /home/${USERNAME}
ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
CMD ["--blueprint", "zsh", "-i"]
