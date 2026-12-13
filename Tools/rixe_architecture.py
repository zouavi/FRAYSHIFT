"""Build the original, texture-free architectural finish in UE 5.8.
Run UnrealEditor-Cmd fps.uproject -run=pythonscript -script=<absolute path> -nullrhi
    -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities
Only writes M_FrayPanels. The runtime supplies the alloy and inlay colours.
"""
import unreal as ue

lib = ue.MaterialEditingLibrary
folder = "/Game/Rixe/Materials"
name = "M_FrayPanels"
asset = folder + "/" + name
if ue.EditorAssetLibrary.does_asset_exist(asset):
    mat = ue.load_asset(asset)
    lib.delete_all_material_expressions(mat)
else:
    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())


mat.set_editor_property("used_with_nanite", True)
mat.set_editor_property("used_with_instanced_static_meshes", True)


def node(cls, x, y):
    return lib.create_material_expression(mat, cls, x, y)


def colour(label, value, y):
    n = node(ue.MaterialExpressionVectorParameter, -900, y)
    n.set_editor_property("parameter_name", label)
    n.set_editor_property("default_value", ue.LinearColor(*value))
    return n


sources = {
    "PositionWS": node(ue.MaterialExpressionWorldPosition, -900, -450),
    "DirectionWS": node(ue.MaterialExpressionPixelNormalWS, -900, -270),
    "Alloy": colour("Alloy", (0.18, 0.24, 0.32, 1), -50),
    "Inlay": colour("Inlay", (0.85, 0.4, 0.03, 1), 200),
}
finish = node(ue.MaterialExpressionCustom, -470, -130)
inputs = []
for key in sources:
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", key)
    inputs.append(pin)
finish.set_editor_property("inputs", inputs)
finish.set_editor_property("description", "Folded alloy / ceramic inlay")
finish.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
finish.set_editor_property("code", """
// Metric projection stays consistent across differently scaled static meshes.
float3 axis = abs(DirectionWS.xyz);
float2 uv = axis.z > max(axis.x,axis.y) ? PositionWS.xy :
            float2(axis.x > axis.y ? PositionWS.y : PositionWS.x, PositionWS.z);
float2 panel = float2(240,120);
float2 p = (uv + float2(20,8)) / panel;
float2 d = frac(p) * panel;
float2 edge = min(d,panel-d);
float seam = min(edge.x,edge.y);
float aa = clamp(max(fwidth(uv.x),fwidth(uv.y)),0.3,6.0);
float detail = saturate(1.0-aa*0.18);
float3 h = frac(floor(p).xyx * float3(.1031,.1030,.0973));
h += dot(h,h.yzx + 33.33);
float variation = frac((h.x+h.y)*h.z);
// Trowel grain, water tracks and a dark contact band at the foot of walls.
float2 cell = floor(uv * float2(1.7,0.93));
float grain = frac(52.982 * frac(dot(cell,float2(0.06711056,0.00583715)))) - 0.5;
float streak = frac(52.982 * frac(floor(uv.x*0.68)*0.06711056));
float3 base = Alloy.rgb * (0.85 + 0.26*variation + grain*0.19*detail);
base *= 1 - (1-axis.z)*0.29*(1-smoothstep(0,42+15*streak,abs(PositionWS.z)));
base *= 1 - detail*(1-axis.z)*0.15*streak*exp2(-0.063*(120-d.y));
float2 access = abs(d-float2(120,60))-float2(72,34);
float hatch = length(max(access,0))+min(max(access.x,access.y),0)-5;
if (variation > 0.78) {
    base *= 1-0.44*detail*(1-smoothstep(0,1.3+aa,abs(hatch)));
    base *= 1-0.09*(1-smoothstep(-1,1,hatch));
}
float vertical = 1.0-step(0.7,axis.z);
float rail = 1.0-smoothstep(7-aa,7+aa,edge.y);
base *= 1.0 - 0.35*rail;
float stripe = 1.0-smoothstep(2-aa,2+aa,abs(d.y-10));
float dash = step(0.34,frac((d.x+d.y)*0.0625));
float mark = step(16,d.x)*step(d.x,68)*step(0.42,variation);
float paint = stripe * lerp(0.045,0.42,vertical) + mark*dash*detail*(1-smoothstep(4,5,abs(d.y-20)));
base = lerp(base, Inlay.rgb, saturate(paint));
float2 bolt = edge - float2(6,5);
base *= 1.0 - detail*0.8*(1-smoothstep(0.7,1.6,length(bolt)));
float vent = step(0.54,variation)*step(0.5,vertical)*step(185,d.x)*step(d.x,222);
base *= 1.0 - 0.68*detail*vent*step(0.45,frac(d.y/4))*step(85,d.y)*step(d.y,102);
float lip = 1-smoothstep(0.1,aa+0.5,abs(seam-1.6));
base += lip*detail*0.052;
return base * lerp(1,0.28+0.72*smoothstep(0.1,aa+0.75,seam),saturate(1-aa*0.1));
""")
for key, source in sources.items():
    assert lib.connect_material_expressions(source, "", finish, key), key
assert lib.connect_material_property(finish, "", ue.MaterialProperty.MP_BASE_COLOR)
for y, prop, value in [(160, ue.MaterialProperty.MP_ROUGHNESS, 0.73), (300, ue.MaterialProperty.MP_METALLIC, 0.14)]:
    scalar = node(ue.MaterialExpressionConstant, -340, y)
    scalar.set_editor_property("r", value)
    assert lib.connect_material_property(scalar, "", prop)
lib.recompile_material(mat)
assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)
ue.log("FRAYSHIFT finish saved")
