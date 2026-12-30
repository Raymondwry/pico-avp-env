set -eu
for i in 2 3 4 5;do
 f=assets/vk/graphs/Ibis/ShaderGraph_$i/graph.frag
 sed "/vec3 color =/a\\
    if(frame.tod.y>.5)color=$1;
" "$f" >v32/test.frag
 glslangValidator -V v32/test.frag -o "$f.spv" >/dev/null
done
