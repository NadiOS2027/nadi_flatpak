#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 3 ]; then
  echo "Usage: $0 <app-id> \"<English Name>\" \"<中文名>\" [electron|chromium|qt|gtk]" >&2
  exit 1
fi

APP_ID="$1"
APP_NAME_EN="$2"
APP_NAME_ZH="$3"
WRAP_MODE="${4:-electron}"

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP_DIR="$ROOT_DIR/apps/$APP_ID"

if [ -e "$APP_DIR" ]; then
  echo "Error: $APP_DIR already exists" >&2
  exit 1
fi

COMMAND_NAME="$(printf '%s' "${APP_ID##*.}" | tr '[:upper:]' '[:lower:]')"
mkdir -p "$APP_DIR"

escape_sed() {
  printf '%s' "$1" | sed -e 's/[\/&]/\\&/g'
}

E_APP_ID="$(escape_sed "$APP_ID")"
E_CMD="$(escape_sed "$COMMAND_NAME")"
E_MODE="$(escape_sed "$WRAP_MODE")"
E_EN="$(escape_sed "$APP_NAME_EN")"
E_ZH="$(escape_sed "$APP_NAME_ZH")"

sed -e "s/@APP_ID@/$E_APP_ID/g" \
    -e "s/@COMMAND_NAME@/$E_CMD/g" \
    -e "s/@WRAP_MODE@/$E_MODE/g" \
    "$ROOT_DIR/templates/electron-wrapper.yml.tmpl" > "$APP_DIR/$APP_ID.yml"

sed -e "s/@APP_ID@/$E_APP_ID/g" \
    -e "s/@APP_NAME_EN@/$E_EN/g" \
    -e "s/@APP_NAME_ZH@/$E_ZH/g" \
    "$ROOT_DIR/templates/metainfo.xml.tmpl" > "$APP_DIR/$APP_ID.metainfo.xml"

cat > "$APP_DIR/README.md" <<EOF
# $APP_NAME_ZH ($APP_ID)

- Wrap mode: \`$WRAP_MODE\`
- Command: \`$COMMAND_NAME\`

## 开发与本地构建

1. 编辑 \`$APP_ID.yml\`，在 \`$COMMAND_NAME\` 模块中填入上游包下载/解压步骤并调用：
   \`/app/bin/nadi-wrap --mode=$WRAP_MODE --app-id=$APP_ID -- <target-binary>\`
2. 在 \`$APP_ID.metainfo.xml\` 补充 \`<categories>\`、\`<releases>\` 和 \`X-Nadi-Tags\` / \`X-Nadi-Note\`。
3. 执行本地测试构建：
   \`\`\`bash
   ./scripts/build-local.sh apps/$APP_ID/$APP_ID.yml
   \`\`\`
EOF

echo "Scaffolded $APP_DIR"
