#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC_DIR="${ROOT_DIR}/launcher-src"
OUT_DIR="${ROOT_DIR}/dist/linux"
BUILD_IMAGE="ptland-launcher-fedora-builder:44"
MANIFEST_URL="${1:-${PTLAND_MANIFEST_URL:-http://localhost:8080/modpack/manifest.json}}"

if ! docker image inspect "${BUILD_IMAGE}" >/dev/null 2>&1; then
  echo "[build-linux] Building Docker builder image (${BUILD_IMAGE})..."
  docker build -t "${BUILD_IMAGE}" -f "${ROOT_DIR}/scripts/Dockerfile.linux-build" "${ROOT_DIR}/scripts"
fi

mkdir -p "${OUT_DIR}"

echo "[build-linux] Configuring and compiling PTLand Launcher..."
echo "[build-linux] Default manifest URL: ${MANIFEST_URL}"

docker run --rm \
  --user "$(id -u):$(id -g)" \
  -v "${SRC_DIR}:/src" \
  -v "${OUT_DIR}:/out" \
  "${BUILD_IMAGE}" \
  bash -lc "
    set -euo pipefail
    cmake -S /src -B /src/build-linux -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX=/out \
      -DENABLE_LTO=OFF \
      -DBUILD_TESTING=OFF \
      -DLauncher_BUILD_LEGACY_JAR=OFF \
      -DLauncher_ENABLE_JAVA_DOWNLOADER=ON \
      -DLauncher_PTLandManifestUrl='${MANIFEST_URL}'
    cmake --build /src/build-linux --parallel
    cmake --install /src/build-linux
    mkdir -p /out/lib
    cp -a /usr/lib64/libquazip1-qt6.so* /out/lib/ 2>/dev/null || true
    cp -a /usr/lib64/libtomlplusplus.so* /out/lib/ 2>/dev/null || true
    cp -a /usr/lib64/libqrencode.so* /out/lib/ 2>/dev/null || true
    strip --strip-unneeded /out/bin/prismlauncher /out/lib/*.so* 2>/dev/null || true
  "

cat > "${OUT_DIR}/run.sh" <<'EOF'
#!/usr/bin/env bash
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export LD_LIBRARY_PATH="${DIR}/lib:${LD_LIBRARY_PATH:-}"
exec "${DIR}/bin/prismlauncher" "$@"
EOF
chmod +x "${OUT_DIR}/run.sh"

echo "[build-linux] Done!"
echo "[build-linux] Run launcher with: ${OUT_DIR}/run.sh"
