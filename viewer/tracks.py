from pathlib import Path
import subprocess,plistlib
ffmpeg=str(next(Path('imgtools/imageio_ffmpeg/binaries').glob('ffmpeg-*')))
def convert(src,out):
 subprocess.run([ffmpeg,'-loglevel','error','-y','-i',str(src),'-af','pan=stereo|c0=0.7*c0+0.3*c1|c1=0.7*c0-0.3*c1,loudnorm=I=-24:TP=-3:LRA=10','-ar','48000','-c:a','aac','-b:a','160k',out],check=True)
root=Path('../export/additional/Wolf/AssetData')
for i,f in enumerate(['W_BD_01.flac','W_BDN_01.flac']):
 convert(root/f,'assets/audio/Wolf'+('Night' if i else '')+'.m4a')
roots={}
for folder in Path('../export/environments').glob('*.asset'):
 roots[plistlib.loads((folder/'Info.plist').read_bytes())['MobileAssetProperties']['EnvironmentKey']]=folder/'AssetData'
for scene,pair in {'Ibis':('I_D_B_01.flac','I_N_B_01.flac'),'Yak':('Y_BD_01.flac','Y_BN_01.flac'),'Hippo':('H_BD_01.flac','H_BN_01.flac'),'Mole':('M_BD_01.flac','M_BN_01.flac'),'Jaguar':('J_W_PW_01.flac','J_BD_01.flac'),'Beluga':('BR_BD_01.flac','BR_BD_02.flac'),'Lobster':('V_D_BD_01.flac','V_N_BD_01.flac')}.items():
 for i,f in enumerate(pair):
  convert(roots[scene]/f,'assets/audio/'+scene+('Night' if i else '')+'.m4a')
