#!/bin/bash
# Build IPK package for OpenWrt

set -e

PACKAGE_NAME="kvstore"
PACKAGE_VERSION="1.0.0"
PACKAGE_ARCH="arm_cortex-a9"
PACKAGE_DEPENDS="protobuf, libgrpc++"

# Create package structure
PKG_DIR="pkg_${PACKAGE_NAME}"
rm -rf "$PKG_DIR"
mkdir -p "$PKG_DIR"
mkdir -p "$PKG_DIR/usr/bin"
mkdir -p "$PKG_DIR/etc/init.d"
mkdir -p "$PKG_DIR/etc/config"

# Copy binaries
cp kvstore-server "$PKG_DIR/usr/bin/"
cp kvstore-client "$PKG_DIR/usr/bin/"

# Create init script
cat > "$PKG_DIR/etc/init.d/kvstore" << 'EOF'
#!/bin/sh /etc/rc.common
# KVStore init script

START=50

start() {
    echo "Starting KVStore server..."
    /usr/bin/kvstore-server &
}

stop() {
    echo "Stopping KVStore server..."
    pkill -f kvstore-server
}
EOF

chmod +x "$PKG_DIR/etc/init.d/kvstore"

# Create control file
mkdir -p "$PKG_DIR/CONTROL"
cat > "$PKG_DIR/CONTROL/control" << EOF
Package: $PACKAGE_NAME
Version: $PACKAGE_VERSION
Architecture: $PACKAGE_ARCH
Maintainer: KVStore Team <support@kvstore.example.com>
Depends: $PACKAGE_DEPENDS
Description: A production-ready gRPC key-value store service
EOF

# Create md5sums
cd "$PKG_DIR"
find . -type f -exec md5sum {} \; > CONTROL/md5sums
cd ..

# Build IPK
tar -czf "${PACKAGE_NAME}_${PACKAGE_VERSION}_${PACKAGE_ARCH}.ipk" -C "$PKG_DIR" .

echo "IPK package created: ${PACKAGE_NAME}_${PACKAGE_VERSION}_${PACKAGE_ARCH}.ipk"

# Cleanup
rm -rf "$PKG_DIR"
