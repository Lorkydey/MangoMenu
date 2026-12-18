// Pre-bake the spinning 3D ember material. No texture generation during gameplay.
using System;
using System.Drawing;
using System.Drawing.Imaging;
public static class EmberMaterial {
  static double clamp(double a) { return Math.Min(1,Math.Max(0,a)); }
  static double smooth(double a) { return a*a*(3-2*a); }
  static double lerp(double a,double b,double t) { return a+(b-a)*t; }
  static double hash(int x,int y,int z) {
    unchecked {
      uint s=(uint)(x*73856093 ^ y*19349663 ^ z*83492791);
      s^=s>>16; s*=0x7feb352d; s^=s>>15; s*=0x846ca68b; s^=s>>16;
      return (s%65536)/65535.0;
    }
  }
  static double field(double x,double y,double z) {
    int a=(int)Math.Floor(x),b=(int)Math.Floor(y),c=(int)Math.Floor(z);
    double tx=smooth(x-a),ty=smooth(y-b),tz=smooth(z-c);
    return lerp(
       lerp(lerp(hash(a,b,c),hash(a+1,b,c),tx),lerp(hash(a,b+1,c),hash(a+1,b+1,c),tx),ty),
       lerp(lerp(hash(a,b,c+1),hash(a+1,b,c+1),tx),lerp(hash(a,b+1,c+1),hash(a+1,b+1,c+1),tx),ty),tz);
  }
  static int channel(double x){return (int)Math.Round(255*clamp(x));}
  public static void Bake(string folder) {
    for(int f=0;f<6;f++)using(Bitmap tex=new Bitmap(128,128,PixelFormat.Format32bppArgb)){
      double t=f*Math.PI/3,cs=Math.Cos(t),sn=Math.Sin(t);
      for(int j=0;j<128;j++) for(int i=0;i<128;i++) {
         double u=(i-63.5)/50,v=(j-63.5)/50,r=Math.Sqrt(u*u+v*v);
         double w=Math.Sqrt(Math.Max(0,1-r*r));
         double x=u*cs-w*sn,y=v,z=w*cs+u*sn;
         double baseRock=field(3*x,3*y,3*z);
         double grit=field(8*x,8*y,8*z)*.65+field(17*x,17*y,17*z)*.35;
         double rim=r+.17*(baseRock-.5)+.09*(grit-.5);
         double alpha=clamp((1.04-rim)*14);
         double fissure=Math.Abs(baseRock*.68+grit*.32-.5);
         double lava=Math.Pow(clamp(1-fissure*8),3);
         double heat=Math.Pow(clamp((rim-.57)*2.5),2)*.95+lava*.84+.30*grit+.08*v;
         double a=.10+heat*1.95,b=.025+Math.Pow(clamp(heat),2)*.9,c=.016+.58*Math.Pow(clamp(heat),6);
         tex.SetPixel(i,j,Color.FromArgb(channel(alpha),channel(a),channel(b),channel(c)));
      }
      tex.Save(System.IO.Path.Combine(folder,"meteor_"+f+".png"),ImageFormat.Png);
    }
  }
}
