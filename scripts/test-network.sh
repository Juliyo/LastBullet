#!/bin/bash
set -euo pipefail

usage() {
    echo "Usage: $0 [--build DIR] [--server PATH] [--client PATH] [--working-directory DIR]"
    echo "       [--port PORT] [--wait-for-players] [--graphics] [--vertice|--distrito|--haneul] [--arsenal|--core|--heist]"
}

fail() {
    echo "$*" >&2
    exit 1
}

cd "$(dirname "$0")/.."
build=build
server=
client=
work=$PWD
port=39617
wait_for_players=false
graphics=false
map=landing
mode=Classic
while (($#)); do
    case "$1" in
        --build|-Build) build=${2:?Expected a build directory}; shift ;;
        --server|-Server) server=${2:?Expected a server path}; shift ;;
        --client|-Client) client=${2:?Expected a client path}; shift ;;
        --working-directory|-WorkingDirectory) work=${2:?Expected a working directory}; shift ;;
        --port|-Port) port=${2:?Expected a port}; shift ;;
        --wait-for-players|-WaitForPlayers) wait_for_players=true ;;
        --graphics|-Graphics) graphics=true ;;
        --vertice|-Vertice) map=vertice ;;
        --distrito|-Distrito) map=distrito ;;
        --haneul|-Haneul) map=haneul ;;
        --arsenal|-Arsenal) mode=Arsenal ;;
        --core|-Core) mode=Core ;;
        --heist|-Heist) mode=Heist ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done
[[ $port =~ ^[1-9][0-9]{0,4}$ && $port -le 65535 ]] || fail "Expected a port from 1 to 65535"
[[ $build == /* ]] || build="$PWD/$build"
server=${server:-"$build/LastBulletServer"}
client=${client:-"$build/LastBullet"}
[[ $server == /* ]] || server="$PWD/$server"
[[ $client == /* ]] || client="$PWD/$client"
if ! $graphics; then client="$build/LastBulletTests"; fi
[[ -x $server && -x $client ]] || fail "Missing executable: check $server and $client"
cd "$work"

bots=4
timeout=60
mode_flag=
case "$mode" in
    Arsenal) mode_flag=--arsenal ;;
    Core) mode_flag=--core ;;
    Heist)
        mode_flag=--heist
        timeout=210
        if [[ $map == haneul ]]; then
            bots=10
        else
            map=distrito
            bots=7
        fi
        ;;
esac
args=(--port "$port" --bots "$bots" --difficulty 3 --goal 3 --map "$map")
if $wait_for_players; then args+=(--wait-for 2); fi

cleanup() {
    for pid in $(jobs -pr); do
        kill "$pid" 2>/dev/null || true
    done
    wait
}
trap cleanup EXIT
trap 'exit 130' INT TERM
"$server" "${args[@]}" ${mode_flag:+"$mode_flag"} >"$build/server.log" 2>"$build/server.err" &
server_pid=$!
sleep 0.3
if ! kill -0 "$server_pid" 2>/dev/null; then
    cat "$build/server.err" >&2
    fail "Server failed to start on port $port"
fi

clients=()
for name in Alpha Bravo; do
    if $graphics; then
        args=(--smoke --size 1280x720 --name "$name" --connect "127.0.0.1:$port")
    else
        args=(--peer "$name" "127.0.0.1:$port" ${mode_flag:+"$mode_flag"} --expect-map "$map")
    fi
    "$client" "${args[@]}" >"$build/$name.log" 2>"$build/$name.err" &
    clients+=("$!")
done

deadline=$((SECONDS + timeout))
for pid in "${clients[@]}"; do
    while kill -0 "$pid" 2>/dev/null; do
        ((SECONDS < deadline)) || fail "Network check timed out after $timeout seconds"
        sleep 0.2
    done
    if ! wait "$pid"; then
        cat "$build/Alpha.err" "$build/Bravo.err" "$build/server.err" >&2
        fail "Network check failed"
    fi
done
cat "$build/Alpha.log" "$build/Bravo.log"

if $graphics; then
    slot=
    pattern="playing $mode, slot ([0-9]+), humans 2, round [0-9]+, map $map"
    for name in Alpha Bravo; do
        log=$(<"$build/$name.log")
        if grep -E '^(ERROR:|WARNING: (MODEL|FILEIO|TEXTURE|SHADER):)' "$build/$name.log" "$build/$name.err" >&2; then
            fail "$name had a rendering or resource error"
        fi
        [[ $log =~ $pattern ]] || fail "$name did not see both players in $mode on $map"
        [[ $slot != "${BASH_REMATCH[1]}" ]] || fail "Two clients were assigned the same slot"
        slot=${BASH_REMATCH[1]}
    done
else
    alpha=$(head -n 1 "$build/Alpha.log")
    bravo=$(head -n 1 "$build/Bravo.log")
    [[ $alpha == "winner "?* && $alpha == "$bravo" ]] || fail "Clients disagree about the winner"
fi
if $wait_for_players && ! grep -q '^Starting with 2 human' "$build/server.log"; then
    fail "Dedicated server did not start after two human clients joined"
fi
echo "Network check passed"
