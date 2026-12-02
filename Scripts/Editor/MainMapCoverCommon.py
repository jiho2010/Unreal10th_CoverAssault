import unreal
def vector_values(v,keys):return [float(getattr(v,k)) for k in keys]
def compare_vec(a,b,rotation=False):
    return all(abs((x-y+180)%360-180 if rotation else x-y)<.001 for x,y in zip(a,b))
def validate_cover(actor,row,source):
    assert isinstance(actor,unreal.CAMainMapCoverActor)
    assert compare_vec(vector_values(actor.get_actor_location(),('x','y','z')),row['location'])
    assert compare_vec(vector_values(actor.get_actor_rotation(),('pitch','yaw','roll')),row['rotation'],True)
    assert compare_vec(vector_values(actor.get_actor_scale3d(),('x','y','z')),row['scale'])
    mapping={'Cover':('cover_mesh','CoverMesh'),'CoverCollision':('interaction_area','InteractionArea'),'Scene':('cover_anchor','CoverAnchor'),'Cube':('base_mesh','BaseMesh'),'HealthBarWidget':('health_bar_widget','HealthBarWidget')}
    names={'DefaultSceneRoot':'Root',**{k:v[1] for k,v in mapping.items()}}
    for expected in source['components']:
        if expected['name'] not in mapping:continue
        prop,_=mapping[expected['name']];c=actor.get_editor_property(prop)
        assert c.get_attach_parent().get_name()==names[expected['parent']],expected['name']+' parent'
        for key,attr,axes,rot in [('location','relative_location',('x','y','z'),False),('rotation','relative_rotation',('pitch','yaw','roll'),True),('scale','relative_scale3d',('x','y','z'),False)]:
            assert compare_vec(vector_values(c.get_editor_property(attr),axes),expected[key],rot),expected['name']+' '+key
        assert compare_vec(vector_values(c.get_world_location(),('x','y','z')),expected['world_location'])
        assert compare_vec(vector_values(c.get_world_rotation(),('pitch','yaw','roll')),expected['world_rotation'],True)
        if isinstance(c,unreal.PrimitiveComponent):
            assert str(c.get_collision_enabled())==expected['collision_enabled'] and str(c.get_collision_object_type())==expected['object_type'],expected['name']+' collision'
            for ch,response in expected['responses'].items():assert str(c.get_collision_response_to_channel(getattr(unreal.CollisionChannel,ch)))==response
            for key,attr in [('overlaps','generate_overlap_events'),('hidden','hidden_in_game'),('visible','visible'),('navigation','can_ever_affect_navigation')]:assert c.get_editor_property(attr)==expected[key],expected['name']+' '+key
        if isinstance(c,unreal.StaticMeshComponent):
            assert c.get_editor_property('static_mesh').get_path_name()==expected['mesh']
            materials=[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]
            assert materials==[m.replace('/Game/Maps/TreatmentStation/','/Game/As/TreatmentStation/') if m else None for m in expected['materials']]
            assert c.get_material(0).get_editor_property('parent') is not None
        if isinstance(c,unreal.BoxComponent):assert compare_vec(vector_values(c.get_unscaled_box_extent(),('x','y','z')),expected['extent'])
        if isinstance(c,unreal.WidgetComponent):assert compare_vec(vector_values(c.get_draw_size(),('x','y')),expected['draw_size']) and str(c.get_widget_space())==expected['space']
    assert actor.get_editor_property('health_component').get_editor_property('maximum_health')==500 and actor.get_editor_property('respawn_delay')==5
    return True
