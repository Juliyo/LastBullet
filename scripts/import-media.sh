#!/bin/bash
set -euo pipefail

usage() {
    echo "Usage: $0 [--media DIR] [--repository URL] [--max-size PIXELS] [--baker PATH]"
}

media=
repository=https://github.com/emf31/LastBullet.git
max_size=2048
baker=
while (($#)); do
    case "$1" in
        --media|-Media) media=${2:?Expected a media directory}; shift ;;
        --repository|-Repository) repository=${2:?Expected a repository URL}; shift ;;
        --max-size|-MaxSize) max_size=${2:?Expected a texture size}; shift ;;
        --baker|-Baker) baker=${2:?Expected the LastBulletBake path}; shift ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done
if [[ ! $max_size =~ ^[1-9][0-9]*$ ]]; then
    echo "Texture size must be a positive integer" >&2
    exit 2
fi

cd "$(dirname "$0")/.."
source scripts/linux-env.sh
python=python3
if [[ $(uname -s) == Linux && -x $lb_cache/python/bin/python ]]; then
    python="$lb_cache/python/bin/python"
fi
if [[ -z $media ]]; then
    cache="$HOME/Library/Caches/LastBullet/original"
    if [[ $(uname -s) == Linux ]]; then
        cache="$lb_cache/original"
    fi
    mkdir -p "$(dirname "$cache")"
    if [[ -e $cache && ! -f $cache/.git/HEAD ]]; then
        cache=$(mktemp -d "$cache.XXXXXXXX")
    fi
    if [[ ! -f $cache/.git/HEAD ]]; then
        git clone --filter=blob:none --no-checkout --depth 1 -- "$repository" "$cache"
    elif [[ $(git -C "$cache" remote get-url origin) != "$repository" ]]; then
        echo "Media cache belongs to another repository. Use --media with a local checkout." >&2
        exit 1
    fi
    git -C "$cache" sparse-checkout set --no-cone '/Desarrollo/BulletTest/media/'
    git -C "$cache" read-tree -mu HEAD
    media="$cache/Desarrollo/BulletTest/media"
fi
if [[ ! -f $media/landing.json ]]; then
    echo "$media does not contain landing.json" >&2
    exit 1
fi

if [[ -z $baker ]]; then
    for candidate in build*/LastBulletBake; do
        if [[ -x $candidate && $candidate -nt $baker ]]; then
            baker=$candidate
        fi
    done
elif [[ ! -x $baker ]]; then
    echo "Cannot execute $baker" >&2
    exit 1
fi
"$python" tools/import_media.py "$media" "$max_size" "$baker"
