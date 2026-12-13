"""Build four new range finishes. Do not edit the level or any existing material."""
import os, unreal
E=unreal.EditorAssetLibrary
M=unreal.MaterialEditingLibrary
MP=unreal.MaterialProperty
OUT=unreal.CustomMaterialOutputType
FOLDER='/Game/LiveFeed/Range/'
NAMES=('M_R9_Diffuser','M_R9_Divider','M_R9_Rubber','M_R9_Hardware')

NOISE="""
float2 scaledUV = plane / 18.0;
float2 cellXY = floor(scaledUV);
float2 blendXY = smoothstep(0.0,1.0,frac(scaledUV));
float4 hc = frac(sin(dot(cellXY,float2(37.12,91.73))+float4(0,37.12,91.73,128.85))*17331.53);
float smudge = lerp(lerp(hc.x,hc.y,blendXY.x),lerp(hc.z,hc.w,blendXY.x),blendXY.y);
float pix = max(length(ddx(plane)),length(ddy(plane)));
float resolved = 1.0-smoothstep(0.16,1.1,pix);
float grit = (frac(sin(dot(floor(plane*3.0),float2(11.71,23.19)))*19747.1)-0.5)*resolved;
"""

DIFFUSER="""
// Nine rows, three columns. The existing lens has a trapezoidal cross section.
float2 q=WP.xy-float2(150.0,0.0);
float2 rowID=floor(q/300.0+0.5);
float2 st=abs(q-300.0*rowID);
float2 grad=max(abs(ddx(WP.xy)),abs(ddy(WP.xy)));
float seed=frac(sin(dot(rowID+2.74,float2(12.1,77.3)))*22173.53);
float dimEnds=1.0-smoothstep(51.0,62.7,st.x);
float sleeve=1.0-smoothstep(60.4,62.0,st.x);
float aaY=clamp(grad.y,0.12,3.5);
float lobe=1.0-smoothstep(1.55,2.99+0.32*aaY,abs(st.y-3.45));
float rail=smoothstep(0.56,0.85+0.38*aaY,st.y)*(1.0-smoothstep(6.15,7.94,st.y));
float visible=1.0-smoothstep(2.1,7.2,grad.y);
float profile=lerp(0.62,rail*(0.083+0.917*lobe),visible);
float prism=1.0+0.055*cos(WP.x*6.28318/1.18)*(1.0-smoothstep(0.14,0.60,grad.x));
float factor=sleeve*(0.18+0.82*dimEnds)*profile*prism*(0.91+0.09*seed);
float3 plastic=Color*(0.19+0.56*lerp(0.74,rail,visible)*sleeve)*(0.91+0.09*seed);
return float4(plastic,factor);
"""

DIVIDER="float2 plane=WP.xz+float2(WP.y*3.11,WP.y*0.52);\n"+NOISE+"""
float margin=min(80.0-abs(WP.x+60.0),95.0-abs(WP.z-95.0));
float foot=1.0-smoothstep(2.0,33.0,WP.z);
float hand=exp(-abs(WP.z-113.0)*0.039) * (1.0-smoothstep(-137.0,-43.0,WP.x));
float rub=saturate(hand*0.84+foot*0.56)*(0.43+0.57*smudge);
float edge=1.0-smoothstep(0.0,5.5,margin);
float grain=0.92+0.15*smudge+0.07*grit;
float3 board=max(Albedo*float3(0.48,0.49,0.50),float3(0.014,0.015,0.016))*grain;
board=lerp(board,float3(0.117,0.103,0.086),foot*(0.08+0.13*smudge));
board*=1.0-0.38*edge;
float gloss=saturate(0.30+0.55*Packed.g+0.074*(smudge-0.5)-0.23*rub);
return float4(board,clamp(gloss,0.34,0.87));
"""
RUBBER="float2 plane=WP.xy;\n"+NOISE+"""
float aisle=abs(frac(WP.y/150.0)-0.5)*150.0;
float seamDist=min(min(-35.0-WP.x,WP.x-RearX),HalfWidth-aisle);
float rim=1.0-smoothstep(0.45,3.4,seamDist);
float groove=1.0-smoothstep(0.0,0.84,abs(seamDist-2.8));
float track=1.0-smoothstep(17.0,52.0,aisle+9.0*(smudge-0.5));
float tread=track*smoothstep(3.0,19.0,seamDist)*(0.38+0.62*smudge);
float dust=(0.12+0.88*smudge)*saturate(1.0-smoothstep(0.1,7.0,seamDist)+0.10*grit);
float rib=cos(WP.y*4.19)*(1.0-smoothstep(0.20,0.76,pix));
float3 rubber=float3(0.026,0.027,0.029)*(0.89+0.24*smudge+0.18*grit+0.047*rib);
rubber*=1.0+0.18*tread-0.32*groove-0.17*rim;
rubber+=float3(0.043,0.035,0.023)*dust;
return float4(rubber,clamp(0.72-0.26*tread+0.08*dust+0.055*rib+0.065*grit,0.34,0.89));
"""
MATNORMAL="""
float p=max(abs(ddx(WP.y)),abs(ddy(WP.y)));
float w=0.078*sin(WP.y*4.19)*(1.0-smoothstep(0.14,0.75,p));
return normalize(float3(0.0,w,1.0));
"""
HARDWARE="float2 plane=WP.xy+float2(WP.z*0.19,WP.z);\n"+NOISE+"""
float b=0.123+0.058*smudge+0.038*grit;
return float4(b,b*1.01,b*1.025,0.33+0.22*smudge);
"""

def need(ok,what):
    if not ok:raise RuntimeError(what)
def node(kind,x,y,**props):
    obj=M.create_material_expression(mat,kind,x,y)
    need(obj,'Node '+str(kind))
    for k,v in props.items():obj.set_editor_property(k,v)
    return obj
def wire(a,b,socket):
    need(M.connect_material_expressions(a,'',b,socket),'Link '+socket)
def out(a,prop):
    need(M.connect_material_property(a,'',prop),'Output '+str(prop))
def param(key,v,y):
    if isinstance(v,tuple):
        return node(unreal.MaterialExpressionVectorParameter,-1200,y,parameter_name=key,default_value=unreal.LinearColor(*v))
    return node(unreal.MaterialExpressionScalarParameter,-1200,y,parameter_name=key,default_value=float(v))
def custom(code,args,kind,x,y):
    sockets=[]
    for key in args:
        ci=unreal.CustomInput()
        ci.set_editor_property('input_name',key)
        sockets.append(ci)
    a=node(unreal.MaterialExpressionCustom,x,y,code=code,inputs=sockets,output_type=kind)
    for key,item in args.items():wire(item,a,key)
    return a
def part(a,alpha):
    b=node(unreal.MaterialExpressionComponentMask,-280,260 if alpha else 0,r=not alpha,g=not alpha,b=not alpha,a=alpha)
    wire(a,b,'')
    return b
def mul(a,b,x,y):
    t=node(unreal.MaterialExpressionMultiply,x,y)
    wire(a,t,'A')
    wire(b,t,'B')
    return t
def panel(args):
    ref=E.load_asset(FOLDER+'Scanned/MI_Scan_DividerFace')
    uv=mul(node(unreal.MaterialExpressionTextureCoordinate,-1650,-330),param('RepeatScale',3.6,-760),-1400,-330)
    rand=node(unreal.MaterialExpressionPerInstanceRandom,-1350,-580)
    offset=node(unreal.MaterialExpressionAdd,-1100,-450)
    wire(uv,offset,'A')
    wire(rand,offset,'B')
    for idx,(k,kind) in enumerate([('D','COLOR'),('ARM','MASKS'),('N','NORMAL')]):
        tex=M.get_material_instance_texture_parameter_value(ref,k) if ref else None
        if tex:
            sample=node(unreal.MaterialExpressionTextureSample,-870,-600+idx*255,texture=tex,sampler_type=getattr(unreal.MaterialSamplerType,'SAMPLERTYPE_'+kind))
            wire(offset,sample,'UVs')
            if k=='N':out(sample,MP.MP_NORMAL)
            else:args['Albedo' if k=='D' else 'Packed']=sample
    if 'Albedo' not in args:args['Albedo']=param('FallbackColor',(.085,.087,.09,1),-160)
    if 'Packed' not in args:args['Packed']=param('FallbackARM',(1,.72,0,1),-20)
    unreal.log('LIVE FEED: R9 divider source '+str(bool(ref)))

def build(i):
    global mat
    name=NAMES[i]
    mat=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,FOLDER.rstrip('/'),unreal.Material,unreal.MaterialFactoryNew())
    need(mat,'Create '+name)
    if i:mat.set_editor_property('used_with_instanced_static_meshes',True)
    wp=node(unreal.MaterialExpressionWorldPosition,-1200,350)
    args={'WP':wp}
    if i==0:args['Color']=param('Color',(1,.96,.90,1),-200)
    if i==1:panel(args)
    if i==2:
        args.update(RearX=param('RearX',-235,450),HalfWidth=param('HalfWidth',75,550))
        out(custom(MATNORMAL,{'WP':wp},OUT.CMOT_FLOAT3,-430,610),MP.MP_NORMAL)
    finish=custom((DIFFUSER,DIVIDER,RUBBER,HARDWARE)[i],args,OUT.CMOT_FLOAT4,-600,10)
    out(part(finish,False),MP.MP_BASE_COLOR)
    scale=part(finish,True)
    if i==0:
        tint=mul(args['Color'],param('Emissive',40,690),-600,660)
        out(mul(tint,scale,-140,480),MP.MP_EMISSIVE_COLOR)
        out(param('Roughness',.46,820),MP.MP_ROUGHNESS)
    else:out(scale,MP.MP_ROUGHNESS)
    if i==3:out(param('Metallic',.72,770),MP.MP_METALLIC)
    M.recompile_material(mat)
    need(E.save_loaded_asset(mat,only_if_is_dirty=False),'Save '+name)
    unreal.log('LIVE FEED: R9 saved '+name)

def verify():
    for name,required in zip(NAMES,[{'Emissive','Roughness'},set(),{'RearX','HalfWidth'},{'Metallic'}]):
        obj=E.load_asset(FOLDER+name)
        need(obj and isinstance(obj,unreal.Material),'Reload '+name)
        scalars={str(k) for k in M.get_scalar_parameter_names(obj)}
        need(required<=scalars,'Not found on '+name+' '+str(required-scalars))
        if name==NAMES[0]:need('Color' in {str(k) for k in M.get_vector_parameter_names(obj)},'Missing Color')
        unreal.log('LIVE FEED: R9 verified '+name)

if 'LF_R9_RUN' in os.environ:
    mode=os.environ['LF_MODE']
    if mode=='install':
        for n in NAMES:need(not E.does_asset_exist(FOLDER+n),'Already exists '+n)
        for i in range(4):build(i)
    elif mode=='verify':verify()
    else:raise RuntimeError(mode)
    unreal.log('LIVE FEED: R9 OK '+mode+' '+os.environ['LF_R9_RUN'])
