# Packs the rendered frames (render.py) into source/assets/pc3d.bin, which the exe carries (resource 480, source/pc_art.h).
#   powershell -File source/pc3d/pack.ps1 -In <render folder>
# Format: "BPC1", int32 width, height, count; count x {char[12] name, int32 x, y, w, h, offset, size}; then the JPEG / PNG files.
# The 2-stick frames are whole pictures on the card colour; the 1- and 4-stick ones hold only the area that differs.
param([Parameter(Mandatory)][string]$In)
$ErrorActionPreference='Stop'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;using System.Collections.Generic;using System.Drawing;using System.Drawing.Drawing2D;using System.Drawing.Imaging;using System.IO;using System.Linq;using System.Runtime.InteropServices;using System.Text;using System.Threading.Tasks;
public static class Pc3dPack{
 const int W=720,H=608;static readonly Color Back=Color.FromArgb(22,30,50);
 class E{public string N;public Rectangle R;public byte[] B;}
 static ImageCodecInfo jpg=ImageCodecInfo.GetImageEncoders().First(c=>c.MimeType=="image/jpeg");
 static Bitmap Load(string f,bool flat){using(var s=new Bitmap(f)){var b=new Bitmap(W,H,flat?PixelFormat.Format24bppRgb:PixelFormat.Format32bppPArgb);using(var g=Graphics.FromImage(b)){if(flat)g.Clear(Back);g.InterpolationMode=InterpolationMode.HighQualityBicubic;g.PixelOffsetMode=PixelOffsetMode.HighQuality;g.DrawImage(s,new Rectangle(0,0,W,H),0,0,s.Width,s.Height,GraphicsUnit.Pixel);}return b;}}
 static byte[] Bits(Bitmap b,int n){var d=b.LockBits(new Rectangle(0,0,W,H),ImageLockMode.ReadOnly,b.PixelFormat);var r=new byte[W*H*n];for(int y=0;y<H;y++)Marshal.Copy(d.Scan0+y*d.Stride,r,y*W*n,W*n);b.UnlockBits(d);return r;}
 static byte[] Jpeg(Bitmap b,Rectangle r,long q){using(var c=b.Clone(r,PixelFormat.Format24bppRgb))using(var m=new MemoryStream())using(var p=new EncoderParameters(1)){p.Param[0]=new EncoderParameter(System.Drawing.Imaging.Encoder.Quality,q);c.Save(m,jpg,p);return m.ToArray();}}
 // Area where two frames really differ: 8 px blocks whose mean difference is more than the renderer's grain.
 static Rectangle Diff(Bitmap a,Bitmap b){var x=Bits(a,3);var y=Bits(b,3);int x0=W,y0=H,x1=0,y1=0;for(int by=0;by<H;by+=8)for(int bx=0;bx<W;bx+=8){int s=0;for(int j=0;j<8;j++)for(int i=0;i<8*3;i++){int k=((by+j)*W+bx)*3+i;s+=Math.Abs(x[k]-y[k]);}if(s>8*8*3*5){x0=Math.Min(x0,bx);y0=Math.Min(y0,by);x1=Math.Max(x1,bx+8);y1=Math.Max(y1,by+8);}}
  if(x1==0)return Rectangle.Empty;x0=Math.Max(0,x0-8);y0=Math.Max(0,y0-8);return Rectangle.FromLTRB(x0,y0,Math.Min(W,x1+8),Math.Min(H,y1+8));}
 static Rectangle Alpha(Bitmap b){var x=Bits(b,4);int x0=W,y0=H,x1=0,y1=0;for(int j=0;j<H;j++)for(int i=0;i<W;i++)if(x[(j*W+i)*4+3]>3){x0=Math.Min(x0,i);y0=Math.Min(y0,j);x1=Math.Max(x1,i+1);y1=Math.Max(y1,j+1);}return Rectangle.FromLTRB(x0,y0,x1,y1);}
 public static string Run(string dir,string dest,long q){var all=new List<E>();var gate=new object();Action<E> add=e=>{lock(gate)all.Add(e);};
  var names=new List<string>();for(int i=0;i<80;i++)names.Add("open{0}_"+i.ToString("000"));for(int i=0;i<41;i++)names.Add("turn{0}_"+i.ToString("000"));names.Add("off{0}");
  Parallel.ForEach(names,n=>{using(var two=Load(Path.Combine(dir,string.Format(n,2)+".png"),true)){add(new E{N=string.Format(n,2),R=new Rectangle(0,0,W,H),B=Jpeg(two,new Rectangle(0,0,W,H),q)});
   foreach(int k in new[]{1,4})using(var o=Load(Path.Combine(dir,string.Format(n,k)+".png"),true)){var r=Diff(two,o);if(!r.IsEmpty)add(new E{N=string.Format(n,k),R=r,B=Jpeg(o,r,q)});}}});
  Parallel.ForEach(from p in new[]{"gpu","cpu","ram","disk","board"} from k in new[]{2,1,4} select "lit"+k+"_"+p,n=>{using(var b=Load(Path.Combine(dir,n+".png"),false)){var r=Alpha(b);using(var c=b.Clone(r,PixelFormat.Format32bppArgb))using(var m=new MemoryStream()){c.Save(m,ImageFormat.Png);add(new E{N=n,R=r,B=m.ToArray()});}}});
  all.Sort((a,b)=>string.CompareOrdinal(a.N,b.N));using(var f=File.Create(dest))using(var w=new BinaryWriter(f)){w.Write(Encoding.ASCII.GetBytes("BPC1"));w.Write(W);w.Write(H);w.Write(all.Count);int at=16+all.Count*36;foreach(var e in all){var n=new byte[12];Encoding.ASCII.GetBytes(e.N).CopyTo(n,0);w.Write(n);w.Write(e.R.X);w.Write(e.R.Y);w.Write(e.R.Width);w.Write(e.R.Height);w.Write(at);w.Write(e.B.Length);at+=e.B.Length;}foreach(var e in all)w.Write(e.B);}
  return string.Join("\n",all.GroupBy(e=>e.N.Split('_')[0]).Select(g=>g.Key+"  "+g.Count()+"  "+g.Sum(e=>e.B.Length)/1024+" KB"));}}
'@
$dest=Join-Path (Split-Path $PSScriptRoot -Parent) 'assets\pc3d.bin'
[Pc3dPack]::Run($In,$dest,86);"$([Math]::Round((Get-Item $dest).Length/1MB,2)) MB"
