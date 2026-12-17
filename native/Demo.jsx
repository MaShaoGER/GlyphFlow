// Creates five standalone comps in a new folder. Never saves or closes the project.
(function(){
    if(!app.project)app.newProject();
    var installed=false,id="com.mashao.GlyphFlow";
    for(var j=0;j<app.effects.length;j++)if(app.effects[j].matchName===id)installed=true;
    if(!installed){alert("请先加载 GlyphFlow.plugin");return;}
    var keys=[[0,0],[13,0],[16,.85],[29,.08],[41,0],[44,.55],[53,0],[72,0],[76,1],[92,.12],[104,0],[107,.66],[117,0],[130,0],[133,.8],[149,0]];
    var labels=["自由流动","吸引","扩散","旋涡","扫过"];
    var names=["SIGNAL FIELD","GRAVITY","RIPPLE","VORTEX","SWEEP"];
    function text(c,str,x,y,size,font,tracking){
        var layer=c.layers.addText(str),prop=layer.property("ADBE Text Properties").property("ADBE Text Document");
        var doc=prop.value;doc.resetCharStyle();doc.resetParagraphStyle();
        doc.font=font;doc.fontSize=size;doc.tracking=tracking;doc.applyFill=true;
        doc.fillColor=[.95,.97,1];doc.applyStroke=false;doc.justification=ParagraphJustification.LEFT_JUSTIFY;
        prop.setValue(doc);layer.property("ADBE Transform Group").property("ADBE Position").setValue([x,y]);
        layer.selected=false;
    }
    app.beginUndoGroup("GlyphFlow 示例");
    try{
        var folder=app.project.items.addFolder("GlyphFlow · 05"),main=null;
        for(var i=0;i<5;i++){
            var c=folder.items.addComp("0"+(i+1)+"  "+labels[i],1080,1920,1,5,30);
            var l=c.layers.addSolid([0,0,0],"GlyphFlow",1080,1920,1,5);
            var fx=l.property("ADBE Effect Parade").addProperty(id);
            fx(10).setValue(i+1);
            if(i===0){
                main=c;
                for(var k=0;k<keys.length;k++){
                    fx(27).setValueAtTime(keys[k][0]/30,keys[k][1]);
                    fx(27).setInterpolationTypeAtKey(k+1,KeyframeInterpolationType.LINEAR,KeyframeInterpolationType.LINEAR);
                }
            }else{
                fx(11).setValue([540,816]);
                fx(12).setValue([1,1.45,1.8,1.55,2.1][i]);
                if(i===1){
                    fx(11).setValueAtTime(0,[270,480]);fx(11).setValueAtTime(2.5,[780,1120]);fx(11).setValueAtTime(5,[270,480]);
                }
                if(i===3)fx(18).setValue(1);
            }
            text(c,names[i],43,1725,74,"Arial-BoldMT",-45);
            text(c,"0"+(i+1)+"   /   05",834,1721,31,"CourierNewPS-BoldMT",0);
            text(c,"GLYPHFLOW     /     40 × 60                                30 FPS     05 SEC",47,1814,21,"CourierNewPSMT",10);
            l.selected=true;
        }
        main.openInViewer();
    }finally{app.endUndoGroup();}
})();
