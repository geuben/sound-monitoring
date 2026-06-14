# Multi-arch base (works on Raspberry Pi arm64/armv7 and x86 dev machines).
FROM python:3.12-slim

WORKDIR /app

COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY app ./app

# DB lives on a mounted volume so it survives container rebuilds and is backup-able.
ENV DB_PATH=/data/sound.db
VOLUME ["/data"]

# Run as non-root; the /data volume is chowned by compose/host as needed.
RUN useradd --create-home appuser
USER appuser

CMD ["python", "-m", "app.main"]
