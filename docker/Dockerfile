# Linux toolchain for building and running EmgTest, so the Linux .so loading path of Svc::Emg can be checked.
# Sources are mounted at run time: /work/fprime and /work/emg-test.
FROM python:3.13-slim-bookworm

RUN apt-get update \
    && apt-get install -y --no-install-recommends build-essential git util-linux procps file \
    && rm -rf /var/lib/apt/lists/*

COPY requirements.txt /tmp/requirements.txt
RUN pip install --no-cache-dir -r /tmp/requirements.txt

RUN git config --system --add safe.directory '*'
WORKDIR /work/emg-test
