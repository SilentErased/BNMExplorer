assert(is_main_thread(), "Run on the Unity main thread")
highlight.settings({width_multiplier=1,start_width=0.025,end_width=0.025,start_color=color(1,0.47,0.12,1),end_color=color(1,0.47,0.12,1)})
local count = highlight.box("UnityEngine.GameObject","RocketShip_Prefab",1)
print("Visible boxes",count)
