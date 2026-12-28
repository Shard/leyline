# The pinned Blood toolchain. Bump BLOOD and SHA together, from the release's SHA256SUMS.txt.
FROM ubuntu:24.04
ARG BLOOD=0.0.25
ARG SHA=0c5e90877eda2a174500dbe02f37b35b0c5e771a7e60919b3eb42cb517fd7e84
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends clang-18 lld-18 llvm-18 libstdc++-13-dev git ca-certificates curl >/dev/null \
 && ln -s /usr/bin/clang-18 /usr/bin/clang && ln -s /usr/bin/clang++-18 /usr/bin/clang++ && ln -s /usr/bin/ld.lld-18 /usr/bin/ld.lld
RUN curl -fsSL -o /tmp/b.tgz https://github.com/anomalyco/blood/releases/download/v$BLOOD/blood-$BLOOD-linux-x86_64.tar.gz \
 && echo "$SHA  /tmp/b.tgz" | sha256sum -c - && mkdir -p /opt/blood && tar -xzf /tmp/b.tgz -C /opt/blood && rm /tmp/b.tgz
ENV PATH=/opt/blood:/usr/local/bin:/usr/bin:/bin BLOOD_CPU=x86-64-v3 HOME=/home/dev
RUN mkdir -p /home/dev && chmod 777 /home/dev
WORKDIR /w
