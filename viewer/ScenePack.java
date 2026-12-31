package local.pico.horizon;

import java.io.*;
import java.net.*;
import java.security.*;
import java.util.*;
import java.util.zip.*;

/** Each chunk is pinned by the signed APK. Keep completed chunks for retries. */
final class ScenePack {
    static final String ORIGIN="https://raw.githubusercontent.com/Raymondwry/pico-avp-env/scene-data/v1/";
    final String key;
    final long expanded;
    final boolean night;
    final String[] parts;
    long total;
    interface Progress {void update(String text);}
    ScenePack(String line) {
        String[] fields=line.split(" ");
        key=fields[0]; expanded=Long.parseLong(fields[1]); night=fields[2].equals("1");
        parts=Arrays.copyOfRange(fields,3,fields.length);
        for(String part:parts) total+=size(part);
    }
    static long size(String part){return Long.parseLong(part.split(":")[0]);}
    static String hash(String part){return part.split(":")[1];}
    static boolean verified(File f,String part)throws Exception {
        if(f.length()!=size(part))return false;
        MessageDigest md=MessageDigest.getInstance("SHA-256");
        try(InputStream in=new FileInputStream(f)){
            byte[] buf=new byte[131072];
            for(int n;(n=in.read(buf))!=-1;)md.update(buf,0,n);
        }
        return MessageDigest.isEqual(md.digest(),hex(hash(part)));
    }
    static byte[] hex(String h){
        byte[] out=new byte[h.length()/2];
        for(int i=0;i<out.length;i++)out[i]=(byte)Integer.parseInt(h.substring(i*2,i*2+2),16);
        return out;
    }
    static void clean(File file){
        File[] children=file.listFiles();
        if(children!=null)for(File child:children)clean(child);
        file.delete();
    }
    static void mkdir(File f)throws IOException{
        if(!f.isDirectory()&&!f.mkdirs())throw new IOException("无法创建目录");
    }
    void install(File root,Progress cb)throws Exception {
        File cache=new File(root,"parts-"+key),tmp=new File(root,"stage-"+key),dest=new File(root,key);
        mkdir(cache);clean(tmp);
        long need=expanded+32L*1024*1024;
        for(String part:parts)if(new File(cache,hash(part)).length()!=size(part))need+=size(part);
        if(root.getUsableSpace()<need)throw new IOException("空间不足");
        long done=0;
        byte[] buf=new byte[131072];
        for(String part:parts){
            File f=new File(cache,hash(part));
            if(!verified(f,part)){
                HttpURLConnection c=(HttpURLConnection)new URL(ORIGIN+key+"/"+hash(part)).openConnection();
                c.setConnectTimeout(15000); c.setReadTimeout(25000);
                c.setRequestProperty("Accept-Encoding","identity");
                try{
                    int code=c.getResponseCode();
                    if(code!=200)throw new IOException("HTTP "+code);
                    try(InputStream in=c.getInputStream();OutputStream out=new FileOutputStream(f)){
                        long count=0;
                        for(int n;(n=in.read(buf))!=-1;){
                            count+=n;
                            if(count>size(part))throw new IOException("大小异常");
                            out.write(buf,0,n);
                            cb.update((done+count)*100/total+"%");
                        }
                    }
                }finally{c.disconnect();}
                if(!verified(f,part)){f.delete();throw new IOException("校验失败");}
            }
            done+=size(part);
        }
        cb.update("安装中");
        mkdir(tmp);
        try {
            Vector<InputStream> streams=new Vector<>();
            try {
                for(String part:parts)streams.add(new FileInputStream(new File(cache,hash(part))));
                try(ZipInputStream zip=new ZipInputStream(new SequenceInputStream(streams.elements()))){
                    long left=expanded;
                    for(ZipEntry entry;(entry=zip.getNextEntry())!=null;){
                        String n=entry.getName();
                        if(!(n.startsWith("assets/scene/"+key+"/")||n.startsWith("assets/maps/"+key+"/"))
                            ||n.contains("..")||n.contains("\\"))throw new IOException("资源路径异常");
                        if(entry.isDirectory())continue;
                        File f=new File(tmp,n.substring(7));
                        mkdir(f.getParentFile());
                        try(OutputStream out=new BufferedOutputStream(new FileOutputStream(f))){
                            for(int r;(r=zip.read(buf))!=-1;){
                                if((left-=r)<0)throw new IOException("资源过大");
                                out.write(buf,0,r);
                            }
                        }
                    }
                    if(left!=0||!new File(tmp,"scene/"+key+"/scene.json").isFile()||
                        !new File(tmp,"maps/"+key+(key.equals("Starfish")?"/Day.ktx":"/Sky.ktx")).isFile()||
                        (night&&!new File(tmp,"maps/"+key+"/Night.ktx").isFile()))throw new IOException("资源不完整");
                }
            }finally{for(InputStream stream:streams)stream.close();}
            if(!tmp.renameTo(dest))throw new IOException("安装失败");
            clean(cache);
        }finally{clean(tmp);}
    }
}
