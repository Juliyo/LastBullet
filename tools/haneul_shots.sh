# shots.sh outdir [regex] [size] : renders the views of tools/haneul_views.txt
cd "$(dirname "$0")/.."; mkdir -p $1; grep -E "${2:-.}" tools/haneul_views.txt > $1/views.txt
LB_HANEUL=${LB_HANEUL-maqueta/m} LB_VIEWS=$1/views.txt LASTBULLET_QUALITY=${Q:-2} ./build/LastBulletMaqueta.exe --demolition-shots $1 --size ${3:-2560x1440} --mute 2>&1 | grep -v "^INFO"
