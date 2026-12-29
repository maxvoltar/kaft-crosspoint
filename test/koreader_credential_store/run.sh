#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
build_dir=$(mktemp -d "${TMPDIR:-/tmp}/crosspoint-credential-store-tests.XXXXXX")
trap 'rm -rf "$build_dir"' EXIT
json_dir="${ARDUINOJSON_DIR:-.pio/libdeps/default/ArduinoJson/src}"
c++ -std=c++20 -Wall -Wextra -Werror -fno-exceptions -I"$json_dir" \
  -Itest/koreader_credential_store/stubs -Ilib/KOReaderSync -Ilib/HttpHeader \
  test/koreader_credential_store/CredentialStoreTest.cpp lib/KOReaderSync/KOReaderCredentialStore.cpp \
  -o "$build_dir/test"
"$build_dir/test"
