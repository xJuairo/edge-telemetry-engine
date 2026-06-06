# ==========================================
# ETAPA 1: Compilación (Builder)
# ==========================================
FROM debian:bookworm-slim AS builder

# Instalamos el compilador y las herramientas necesarias
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    ninja-build \
    git \
    python3 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Copiamos las reglas de CMake y el código fuente
COPY CMakeLists.txt .
COPY src/ ./src/

# Generamos y compilamos el binario en modo Release
RUN mkdir build && cd build && \
    cmake -G Ninja -DCMAKE_BUILD_TYPE=Release .. && \
    ninja

# ==========================================
# ETAPA 2: Producción (Runtime)
# ==========================================
FROM debian:bookworm-slim

WORKDIR /app

# Magia pura: Solo copiamos el ejecutable ya compilado desde la Etapa 1
# Dejamos atrás los gigabytes de compiladores y código fuente
COPY --from=builder /app/build/motor_ingesta .

# Le indicamos a Fargate/Docker qué puerto vamos a usar
EXPOSE 8080

# Comando de arranque del microservicio
CMD ["./motor_ingesta"]