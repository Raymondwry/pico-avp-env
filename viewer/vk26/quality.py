from pathlib import Path
p=Path('xr.c')
s=Path('vk26/batchxr.c').read_text().replace('int samples = 0;', 'int samples = 0, overload = 0, spare = 0;')
s=s.replace('swap[i], { { 0, 0 }, { extent.width, extent.height }','swap[i], { { (width[i]-extent.width)/2, (height[i]-extent.height)/2 }, { extent.width, extent.height }')
a=s.index('                        if (!rates && (load')
b=s.index('                        samples = 0;',a)
s=s[:a]+'''                        __android_log_print(4, "Horizon", "stereo load %.2f scale %.2f", load, scale);
                        // Ignore short spikes. Keep a centered viewport under the fixed rate map.
                        overload = load>1.08f ? overload+1 : 0;
                        spare = load<.83f ? spare+1 : 0;
                        if (overload>=2) {
                            scale=fmaxf(.80f,scale-.0625f);
                            overload=0;
                        } else if (spare>=3) {
                            scale=fminf(1.f,scale+.03125f);
                            spare=0;
                        }
'''+s[b:]
p.write_text(s)
p=Path('vk_rt.c')
s=Path('vk26/compact.c').read_text().replace('    scene_begin.renderArea.extent = extent;', '''    VkOffset2D origin={(dst->width-extent.width)/2,(dst->height-extent.height)/2};
    scene_begin.renderArea=(VkRect2D){origin,extent};''').replace('viewport = { 0, 0, (float)extent.width','viewport = { origin.x, origin.y, (float)extent.width').replace('scissor = { { 0, 0 }, extent };','scissor = { origin, extent };').replace('graph_begin.renderArea.extent = extent;', 'graph_begin.renderArea = scissor;').replace('post_begin.renderArea.extent = extent;', 'post_begin.renderArea = scissor;')
p.write_text(s)
