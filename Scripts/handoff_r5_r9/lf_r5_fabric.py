"""Room 205 measured fabric patterns. Geometry in cm, Z up. Run from LiveFeed/Scripts."""
import json, math
from pathlib import Path
import numpy as np
from lf_props_interior import Mesh, write_glb, smooth, norm, rotm
from numpy import sin, cos, exp, pi

def xyz(*args):
    return np.stack(np.broadcast_arrays(*args), -1)

def hem(m,p,slot,r):
    m.tube(p,r,slot,6,C=(.08,.12,0))

def cloth(m,p,slot,soil=0.1,crease=0,reverse=False,back=True,uv=None):
    # Geometry-derived cavity shading kept separate from the scanned material.
    n=norm(np.cross(np.gradient(p,axis=1),np.gradient(p,axis=0)))
    if reverse:n=-n
    lap=np.gradient(np.gradient(p,axis=1),axis=1)+np.gradient(np.gradient(p,axis=0),axis=0)
    occlusion=np.clip(np.sum(n*lap,axis=-1)*.10+crease,0,.48)
    m.grid(p,slot,uv=uv,flip=reverse,C=xyz(occlusion,soil,0),both=back)

def ShowerCurtain(m):
    # Nonuniform ring spacing, one long unsupported span. At each hook the
    # unwarped top edge passes through the ring, independent of lower folds.
    stations=np.array([4,10,20,28,47,59,66,81,94],float)
    n=len(stations)-1
    t,v=np.meshgrid(np.linspace(0,n,113),np.linspace(0,1,61))
    y=np.interp(t,np.arange(n+1),stations)
    gap=np.diff(stations)[np.minimum(t.astype(int),n-1)]
    depth=np.interp(t,np.arange(n+1),[3,5.5,3.6,5,2.8,6,4.5,2.4,5.2])
    sag=(.75+.035*(gap-6)**2)*sin(pi*t)**2
    fan=smooth(0,.92,v)
    phase=pi*t+fan*(1.05*sin(t*1.35+v*3.1)+.29*sin(3.4*t+v*6.5))
    z=196.3-172*v-sag*(1-v)**4+fan*(2.1*cos(1.9*t)+1.5*sin(.8*t+2))
    y=y+fan*(1.35*t+1.1*sin(1.2*t+4*v))+.5*v*sin(2.1*t+v*5.8)
    wave=sin(phase)+.24*sin(2*phase+.4*v)+.14*sin(3*phase)
    tension=.42*sin(8*t+17*v)*exp(-((v-.17)/.13)**2)*sin(t*pi)**2
    x=depth*wave*(.59+.36*v)+tension+v*(1.7*sin(t+6*v)+.5*cos(4*t-13*v))
    # Pull the hem over the exterior of the tub. Rod is 3 cm inside the lip.
    x-=smooth(.51,.92,v)*4.3
    x-=smooth(65,42,z)*np.logaddexp(0,x+3.65)
    p=xyz(x,y,z)
    soil=.05+smooth(65,25,z)*(.2+.13*sin(t*3+v)**2+.17*sin(8*t)**8)
    cloth(m,p,"ShowerVinyl",soil,.09*(1+sin(phase)),uv=xyz(t*.193,v*1.72))
    for line in (p[0],p[-1],p[:,0],p[:,-1]):hem(m,line,"ShowerVinyl",.17)
    for line in (p[1],p[-2]):hem(m,line,"ShowerVinyl",.085)
    m.rod((0,0,198.5),(0,152,198.5),1.25,"Chrome",20)
    a=np.linspace(0,2*pi,24,endpoint=False)
    for yy in stations:
        m.tube(xyz(1.83*cos(a),yy+.22*cos(a),197.35+2.85*sin(a)),.19,"Chrome",7,closed=True)
        m.tube(xyz(-.04,yy+.70*cos(a),194.55+.70*sin(a)),.13,"Chrome",6,closed=True)
    for yy in (.7,151.3):
        m.lathe([(3.2,0),(3.2,.5),(1.9,1.4),(1.3,1.6)],"Chrome",20,pos=(0,yy,198.5),rot=(0,0,90 if yy>5 else -90))
    # Used washcloth following the enamel lip. The tub starts at x=-3 here.
    from scipy.interpolate import PchipInterpolator
    path=np.array([[-6,11],[-5,20],[-5,33],[-4.3,39],[-2,40.35],[3.5,40.35],[7.4,39.4],[9.8,34],[12.2,28]])
    arc=np.r_[0,np.linalg.norm(np.diff(path,axis=0),axis=1).cumsum()]
    u,s=np.meshgrid(np.linspace(0,1,37),np.linspace(0,arc[-1],49))
    x,z=np.moveaxis(PchipInterpolator(arc,path)(s),2,0)
    flex=smooth(42,25,z)
    x+=flex*(.89*sin(13*u+s*.11)+.41*cos(19*u)-.2)
    z+=flex*(3.4*u+1.1*sin(7*u))+.24*sin(15*u+s*.13)
    y=110+u*21+1.8*sin(.07*s)+flex*(1.7*u+.45*sin(18*u))
    q=xyz(x,y,z)
    cloth(m,q,"Towel",.14+.4*flex)
    for line in (q[0],q[-1],q[:,0],q[:,-1],q[2]):hem(m,line,"Towel",.21)
    # Travel shampoo and pump bottle at the far end of the rim.
    for yy,r,h,body,cap in [(137,2.2,8.2,"PlasticWhite","BlueCap"),(144,2.75,13.9,"BrownGlass","Dark")]:
        pos=(1.8,yy,39.04)
        m.lathe([(0,0),(.86*r,0),(r,.28),(r,h-1.8),(.94*r,h-1),(.51*r,h-.5),(.41*r,h),(0,h)],body,24,pos)
        m.lathe([(1.32,h-.21),(1.32,h+1.21),(1.21,h+1.38),(0,h+1.38)],cap,24,pos)
        m.lathe([(r+.025,1.8),(r+.025,h*.7)],"PaperWhite",24,pos)
        if yy==144:
            m.rod((1.8,yy,54),(1.8,yy,56.2),.37,cap,10)
            m.rbox((4.2,1.75,.82),.32,cap,(.85,yy,56.3))

def edge(x):
    return 266+12*sin((x-230)/38)+5*sin(x/14)+2*cos(x/8)-.18*(x-290)

def ridge(d,w):
    return exp(-(d/w)**2)

def sheetZ(x,y):
    # Tension ridges spreading from the left hand pull, pressed flat under pillows.
    t=y-edge(x)
    a=1.8*ridge(t-16+5*sin(x/19),4.8)+3.9*ridge(t-8-4*sin(x/24),5)
    a+=2.7*ridge(y-274-.42*(x-241)-5*cos(x/21),5.3)
    a+=1.6*ridge(y-310+.13*(x-245)+4*sin(x/24),3.5)
    a+=.75*(sin(x*.27+y*.39+sin(y/5))+.38*cos(.44*x-.87*y))
    return 58.4+smooth(2,12,t)*smooth(329,294,y)*np.maximum(.04,a+.45)+.15*cos(x/8+y/12)

def sheet(m,quilt):
    # Roll over the sides using arc-length coordinates, with slack gathered
    # towards each foot corner. Map UVs from cut dimensions, not world position.
    u,v=np.meshgrid(np.linspace(-1,1,115),np.linspace(0,1,81 if quilt else 59))
    a=u*(111 if quilt else 92)
    b=np.abs(a);side=np.maximum(0,b-72)
    x=290+np.sign(a)*(np.minimum(72,b)+7*sin(np.minimum(side/7,pi/2)))
    if quilt:
        length=edge(x)-175
        y0=-48+v*(length+48)
        foot=np.maximum(0,-y0)
        y=175+np.maximum(y0,0)-7*sin(np.minimum(foot/7,pi/2))
    else:
        foot=0*u
        y=229+v*140
    skirt=np.hypot(side,foot)
    drape=7*(1-cos(np.minimum(skirt/7,pi/2)))+np.maximum(0,skirt-7*pi/2)
    drape=np.minimum(drape,54-1.25*cos(a/9))
    sideWeight=smooth(2,26,side)
    if quilt:x+=np.sign(a)*smooth(0,11,side)*2.8
    x+=np.sign(a)*sideWeight*(3.5+1.65*sin(.26*y+1.3*cos(y*.12)+b*.05)+1.1*cos(y*.52+u))
    y-=smooth(3,37,foot)*(4+1.8*cos(.21*a+.03*foot)+1.3*sin(a*.37-.04*foot))
    # Unfurl a corner instead of collapsing the excess width into one vertex.
    phi=np.arctan2(foot,side+.001)
    gusset=smooth(0,13,side)*smooth(0,14,foot)
    r=gusset*(.38*skirt+3.5*sin(10*phi+.015*skirt))
    x+=np.sign(a)*r*cos(phi)
    y-=r*sin(phi)
    if quilt:
        t=edge(x)-y
        ripple=2.4*ridge(t-17-10*sin(x/27),6)+1.8*ridge(t-32-5*cos(x/12),4)
        ripple+=1.7*ridge(x-249-.61*(y-223),5)+2.1*ridge(y-189+.32*(x-295),5)
        stitch=.26*(cos(.38*a+.5*sin(6*v))+sin(.41*y0+.6*cos(a/5)))
        z=61.0+stitch+(ripple+.43*cos(.3*y0+.23*a))*smooth(18,0,skirt)
        z+=(3.1+.9*sin(x/17))*ridge(t-4,4.1)*smooth(20,0,side)
        z+=.75*sin(20*u+4*v)+1.4*sideWeight
        slot="Bedspread"
    else:
        z=sheetZ(x,y)-1.4*sideWeight
        slot="Sheet"
    if quilt:z+=1.0*smooth(13,3,t)+1.7*smooth(5,22,side)
    z-=drape
    p=xyz(x,y,z)
    dirt=.10+.29*smooth(28,5,z)+.09*cos(a*.13+4*v)**4
    cloth(m,p,slot,dirt,uv=xyz(a*.01,v*(1.51 if quilt else 1.4)))
    if quilt:
        for path in (p[-1],p[0],p[:,0],p[:,-1]):hem(m,path,slot,.46)
        hem(m,p[-2],slot,.14)
        # A padded turned-back edge, dark on the underside.
        c=p[-1]
        theta=np.linspace(0,pi,9)[:,None]
        fold=xyz(c[:,0],c[:,1]+1.7*sin(theta),c[:,2]-1.0*(1-cos(theta)))
        cloth(m,fold,slot,.11,.14*(1-cos(theta)))
        hem(m,fold[-1],slot,.25)
    else:
        for path in (p[:,0],p[:,-1]):hem(m,path,slot,.21)
    return p

def Room_Bedspread(m):sheet(m,True)
def Room_TopSheet(m):sheet(m,False)

def pillow(m,which):
    # Build in the bed frame then undo the map's baked-in yaw and roll.
    cx,cy,yaw,roll,rx,ry=[(324,347,176,-7,33,21),(252,338,162,3,31,20)][which]
    u,v=np.meshgrid(np.linspace(-1,1,61),np.linspace(-1,1,43))
    l=np.maximum((1-u*u)*(1-v*v),0)
    f=l**.45
    xx=rx*u*(.98-.058*v*v+.016*sin(7*v))
    yy=ry*v*(1-.07*u*u+.016*cos(7*u+which))
    a=np.radians(yaw)
    x=cx+xx*cos(a)-yy*sin(a)
    y=cy+xx*sin(a)+yy*cos(a)
    y=np.minimum(y,370.7-.4*sin(.4*x))
    rim=3.1+1.15*sin(3*u+which)*cos(4*v)+.52*cos(10*u+5*v)
    # Narrow pinches trace inward from the stitched border.
    pleats=0
    for j in range(7):
        pleats+=ridge(u+.83-.27*j+.09*cos(5*j+which)+.21*v*sin(j*13+which)+.045*sin(5*v+j),.032+.009*(j%3))*np.abs(v)**3
    pleats+=(.5+.5*cos(v*21+5*u+4*cos(3*v)+sin(6*v)))**4*np.abs(u)**4
    dent=6.7*ridge(u-.19+.32*which,.43)*ridge(v+.12,.62)
    floor=sheetZ(x,y)
    hi=floor+rim+f*(11.7-dent-2.35*pleats+1.45*sin(3*v+which)+.4*sin(9*u+4*v))
    lo=floor+rim*(1-l**.34)**2
    # Keep the seam attached while compressing the lower face against the sheet.
    hi=np.maximum(hi,lo+.3*f)
    mat=rotm(yaw,0,roll)
    def local(z): return (xyz(x,y,z)-[cx,cy,56.5])@mat
    top=local(hi)
    cloth(m,top,"Pillow",.13+.12*f,.1*pleats,back=False)
    cloth(m,local(lo),"Pillow",.18,.2,reverse=True,back=False)
    path=np.concatenate([top[0],top[1:,-1],top[-1,-2::-1],top[-2:0:-1,0]])
    m.tube(path,.25,"Pillow",6,closed=True)

def PillowA(m):pillow(m,0)
def PillowB(m):pillow(m,1)

def build(folder):
    folder=Path(folder)
    folder.mkdir(parents=True,exist_ok=True)
    info={}
    for fn in (ShowerCurtain,Room_Bedspread,Room_TopSheet,PillowA,PillowB):
        name="SM_R205_"+fn.__name__
        m=Mesh(name)
        fn(m)
        data=m.data()
        for slot,P,N,UV,C,F in data:
            assert all(np.isfinite(a).all() for a in (P,N,UV,C))
            assert F.min()>=0 and F.max()<len(P)
            assert np.min(np.linalg.norm(N[F.reshape(-1)],axis=1))>.99
        coords=np.concatenate([row[1] for row in data])
        info[name]=dict(tris=write_glb(m,folder/(name+".glb")),slots=[d[0] for d in data],
                        span=np.ptp(coords,axis=0).round(3).tolist())
        print(name,info[name])
    (folder/'meshes.json').write_text(json.dumps(info,indent=2))

if __name__=="__main__":
    import sys
    build(sys.argv[1])
