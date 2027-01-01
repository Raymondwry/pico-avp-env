package local.pico.horizon;

import java.io.*;
import java.util.zip.*;

final class Legacy {
    static final String SOURCE="3837553624:179842b03307f263f7646485ff1380bd29dde2cd0c77e19e2105e12a57c24089";

    static void restore(File root, File backup, Iterable<ScenePack> packs) throws Exception {
        if(!ScenePack.verified(backup,SOURCE))throw new IOException("Invalid Stage 650 backup");
        byte[] buffer=new byte[262144];
        try(ZipFile zip=new ZipFile(backup)){
            for(ScenePack pack:packs){
                String key=pack.key;
                File dest=new File(root,key),tmp=new File(root,"restore650-"+key);
                if(dest.exists()){
                    check(dest,pack);
                    continue;
                }
                ScenePack.clean(tmp);
                java.util.Enumeration<? extends ZipEntry> entries=zip.entries();
                while(entries.hasMoreElements()){
                    ZipEntry entry=entries.nextElement();
                    String name=entry.getName();
                    if(entry.isDirectory()||!(name.startsWith("assets/maps/"+key+"/")||
                        name.startsWith("assets/scene/"+key+"/")))continue;
                    if(name.contains("..")||name.contains("\\"))throw new IOException(name);
                    File file=new File(tmp,name.substring(7));
                    ScenePack.mkdir(file.getParentFile());
                    CRC32 crc=new CRC32();
                    try(InputStream in=zip.getInputStream(entry);OutputStream out=new FileOutputStream(file)){
                        for(int n;(n=in.read(buffer))!=-1;){
                            out.write(buffer,0,n);
                            crc.update(buffer,0,n);
                        }
                    }
                    if(crc.getValue()!=entry.getCrc())throw new IOException(name);
                }
                check(tmp,pack);
                if(dest.exists()||!tmp.renameTo(dest))throw new IOException(key);
            }
        }
    }
    private static void check(File dir,ScenePack pack)throws IOException{
        String key=pack.key;
        if(!new File(dir,"scene/"+key+"/scene.json").isFile()||
           !new File(dir,"maps/"+key+(key.equals("Starfish")?"/Day":"/Sky")+".ktx").isFile()||
           (pack.night&&!new File(dir,"maps/"+key+"/Night.ktx").isFile()))
            throw new IOException("Incomplete "+key);
    }
}
