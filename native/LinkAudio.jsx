// Select AE's generated Audio Amplitude layer and the layer with GlyphFlow.
(function(){
    var c=app.project.activeItem;
    if(!(c instanceof CompItem)){alert("请先打开合成");return;}
    var selected=c.selectedLayers,source=null,target=null;
    for(var i=0;i<selected.length;i++){
        var effects=selected[i].property("ADBE Effect Parade");
        if(!effects)continue;
        if(effects.numProperties>=3 && effects(3).matchName=="ADBE Slider Control" && effects(3)(1).numKeys)source=selected[i];
        var fx=effects.property("com.mashao.GlyphFlow");
        if(fx)target=fx;
    }
    if(!source||!target||selected.length!==2||target.propertyGroup(2).index===source.index){
        alert("请同时选中音频振幅层和要驱动的 GlyphFlow 图层");return;
    }
    var drive=target.property("com.mashao.GlyphFlow-0027");
    if(drive.expression){alert("音频驱动已有表达式，已保留。");return;}
    if(c.layer(source.name).index!==source.index){alert("请先为音频振幅层设置唯一名称");return;}
    var name=source.name.replace(/\\/g,"\\\\").replace(/"/g,'\\"');
    app.beginUndoGroup("GlyphFlow 音频驱动");
    try{
        drive.expression='var amp=thisComp.layer("'+name+'").effect(3)(1);\nlinear(amp,0,25,0,1);';
    }finally{app.endUndoGroup();}
})();
