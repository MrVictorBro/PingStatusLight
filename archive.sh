#!/usr/bin/env bash
set -euo pipefail

# Имя проекта: используется в названии архива и корневой папки внутри архива
PROJECT_NAME="PingStatusLight"

# Файлы и директории, исключаемые из архива
ITEMS_TO_EXCLUDE=(
    .git
    .idea
    .pio
    .vscode
    .gitignore
    archive.sh
    data/certs
    data/melody
#    "tests/01-дальность 11-2026"
    tests
)

# Пути к директориям
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$SCRIPT_DIR"
CONFIG_FILE="$PROJECT_DIR/include/Config.h"

# Версия прошивки по умолчанию
DEFAULT_VERSION="0.1.0"

# Получение версии прошивки
FIRMWARE_VERSION="${1:-}"

if [[ -z "$FIRMWARE_VERSION" ]]; then
    if [[ -f "$CONFIG_FILE" ]]; then
        FIRMWARE_VERSION="$(sed -nE 's/^[[:space:]]*constexpr[[:space:]]+char[[:space:]]+FIRMWARE_VERSION\[\][[:space:]]*=[[:space:]]*"([0-9]+\.[0-9]+\.[0-9]+)"[[:space:]]*;.*/\1/p' "$CONFIG_FILE")"
    else
        FIRMWARE_VERSION="$DEFAULT_VERSION"
    fi
fi

# Проверка формата версии
if [[ ! "$FIRMWARE_VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Ошибка: некорректная версия прошивки" >&2
    exit 1
fi

ARCHIVE_NAME="${PROJECT_NAME}_v${FIRMWARE_VERSION}.zip"
PROJECT_FOLDER="${PROJECT_NAME}_v${FIRMWARE_VERSION}"

# Проверка необходимых утилит
if ! command -v tar >/dev/null 2>&1; then
    echo "Ошибка: команда tar не найдена" >&2
    exit 1
fi

# Формирование списка исключений
EXCLUDE_ARGS=()

for item in "${ITEMS_TO_EXCLUDE[@]}"; do
    EXCLUDE_ARGS+=("--exclude=./$item")
done

# Создание временной директории
TEMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TEMP_DIR"' EXIT

mkdir -p "$TEMP_DIR/$PROJECT_FOLDER"

echo "Директория проекта: $PROJECT_DIR"
echo "Версия прошивки: $FIRMWARE_VERSION"
echo "Подготовка файлов..."

# Копирование проекта с учётом исключений
tar -C "$PROJECT_DIR" "${EXCLUDE_ARGS[@]}" -cf - . |
    tar -C "$TEMP_DIR/$PROJECT_FOLDER" -xf -

echo "Создание архива..."

(
    cd "$TEMP_DIR"

    if command -v zip >/dev/null 2>&1; then

        zip -q -r "$ARCHIVE_NAME" "$PROJECT_FOLDER"

    elif command -v powershell.exe >/dev/null 2>&1; then

        export ARCHIVE_NAME PROJECT_FOLDER

        powershell.exe -NoProfile -NonInteractive -Command '
            $ErrorActionPreference = "Stop"
            Add-Type -AssemblyName System.IO.Compression.FileSystem

            $root = (Get-Location).Path
            $source = Join-Path $root $env:PROJECT_FOLDER
            $target = Join-Path $root $env:ARCHIVE_NAME

            [System.IO.Compression.ZipFile]::CreateFromDirectory(
                $source,
                $target,
                [System.IO.Compression.CompressionLevel]::Optimal,
                $true
            )
        '

    else

        echo "Ошибка: не найдены zip и powershell.exe" >&2
        exit 1

    fi
)

# Перемещение архива в корень проекта
mv -f "$TEMP_DIR/$ARCHIVE_NAME" "$PROJECT_DIR/$ARCHIVE_NAME"

echo "Готово!"
echo "Архив: $PROJECT_DIR/$ARCHIVE_NAME"
