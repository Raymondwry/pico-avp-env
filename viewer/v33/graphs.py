import vk_pack as v,json
from graph_compile import SCENES
for k in SCENES:
 print(k,v.pack_scene(k,json.load(open('night_exposure.json'))))
