// One solid, two effects. Only Fractal Noise Evolution has keyframes.
(function(){
    if(!app.project)app.newProject();
    var id="com.mashao.GlyphFlow",installed=false;
    for(var i=0;i<app.effects.length;i++)if(app.effects[i].matchName===id)installed=true;
    if(!installed){alert("请先安装 GlyphFlow 0.3.0");return;}
    app.beginUndoGroup("GlyphFlow 分形杂色");
    try{
        var c=app.project.items.addComp("GlyphFlow · 单层分形杂色",1080,1920,1,5,30);
        var l=c.layers.addSolid([0,0,0],"Fractal Noise + GlyphFlow",1080,1920,1,5);
        var effects=l.property("ADBE Effect Parade");
        var noise=effects.addProperty("ADBE Fractal Noise");
        function param(n){return noise.property("ADBE Fractal Noise-"+n);}
        param("0004").setValue(175);
        param("0005").setValue(-28);
        param("0010").setValue(320);
        param("0015").setValue(3.5);
        var evolution=param("0023");
        evolution.setValueAtTime(0,0);
        evolution.setValueAtTime(5,400);
        for(var k=1;k<=2;k++)evolution.setInterpolationTypeAtKey(k,KeyframeInterpolationType.LINEAR,KeyframeInterpolationType.LINEAR);
        var fx=effects.addProperty(id);
        if(!fx.property(id+"-0037"))throw Error("Requires GlyphFlow 0.3.0");
        fx.property(id+"-0037").setValue(2);
        fx(2).setValue(40);fx(3).setValue(70);
        fx(5).setValue([540,960]);fx(6).setValue(96);fx(7).setValue(96);
        fx(16).setValue(0);
        l.selected=true;fx.selected=true;
        c.openInViewer();
    }finally{app.endUndoGroup();}
})();
