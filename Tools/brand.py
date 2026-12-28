"""Import the wall brand with scan-scale forged metal, dry tow and ash."""
import sys
import unreal as u
sys.path.insert(0,u.Paths.convert_relative_path_to_full(u.Paths.project_dir())+'/Tools')
import chapel as c

styles = {
    'Forge': (c.ROCK,(.52,.43,.38),.48,.76),
    'Carbon': (c.ROCK,(.09,.069,.053),.87,0),
    'Ash': (c.ROCK,(1.34,1.13,.98),.94,0),
    'Tow': (c.WOOD,(.68,.36,.16),.89,0),
    'Edge': (c.ROCK,(1.23,.79,.37),.39,.71),
    'Ember': (c.ROCK,(.24,.08,.018),.87,0),
}
finishes = {'Oak': c.material('Oak')}
for key,(base,tint,roughness,metal) in styles.items():
    c.FINISHES[key] = (base,tint,roughness)
    mat = c.material(key,True,(6.,7.) if base == c.ROCK else (7.,12.))
    def expression(name,x,y,**values):
        n=c.GRAPH.create_material_expression(mat,getattr(u,'MaterialExpression'+name),x,y)
        n.set_editor_properties(values)
        return n
    if metal:
        c.GRAPH.connect_material_property(expression('Constant',-260,-504,r=metal),'',u.MaterialProperty.MP_METALLIC)
    if key=='Ember':
        heat=expression('VectorParameter',-480,-576,parameter_name='Smoulder',default_value=u.LinearColor(2.8,.21,.014,1))
        c.GRAPH.connect_material_property(heat,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    c.GRAPH.recompile_material(mat)
    finishes[key]=c.save(mat)
c.build('Brand',finishes,True)
