// Self-contained, editable AE layers. No footage or third-party fonts required.
(function(){
    if(!app.project)app.newProject();
    var id="com.mashao.GlyphFlow",found=false;
    for(var i=0;i<app.effects.length;i++)if(app.effects[i].matchName===id)found=true;
    if(!found){alert("请先加载 GlyphFlow 0.2.0 或更高版本");return;}
    app.beginUndoGroup("GlyphFlow 图层示例");
    try{
        var folder=app.project.items.addFolder("GlyphFlow · Layers");
        function comp(name,w,h){return folder.items.addComp(name,w,h,1,5,30);}
        function label(c,str,x,y,w,h,color){
            var l=c.layers.addText(str),p=l.property("ADBE Text Properties").property("ADBE Text Document"),d=p.value;
            d.font="Arial-BoldMT";d.fontSize=200;d.applyFill=true;d.fillColor=color;d.applyStroke=false;
            p.setValue(d);
            var r=l.sourceRectAtTime(0,false),t=l.property("ADBE Transform Group");
            t.property("ADBE Anchor Point").setValue([r.left+r.width/2,r.top+r.height/2]);
            t.property("ADBE Position").setValue([x,y]);
            t.property("ADBE Scale").setValue([100*w/r.width,100*h/r.height]);
            return l;
        }
        var mask=comp("SOURCE  ·  修改这里的文字",1080,1080);
        label(mask,"GLYPH",540,312,945,365,[.2,.78,1]);
        var word=label(mask,"FLOW",540,766,945,365,[1,.32,.09]);
        var pos=word.property("ADBE Transform Group").property("ADBE Position");
        pos.setValueAtTime(0,[540,766]);pos.setValueAtTime(2.5,[540,708]);pos.setValueAtTime(5,[540,766]);
        var sheet=comp("ATLAS  ·  替换四个符号",256,256);
        var colors=[[1,.35,.12],[.75,1,.15],[.98,.98,1],[.25,.5,1]];
        for(i=0;i<4;i++)label(sheet,["X","+","O","/"][i],64+128*(i%2),64+128*Math.floor(i/2),98,98,colors[i]);
        function create(name,channel,mix,atlas){
            var c=comp(name,1080,1080);
            var map=c.layers.add(mask);map.enabled=false;
            if(atlas){var a=c.layers.add(sheet);a.enabled=false;}
            var l=c.layers.addSolid([0,0,0],"GlyphFlow",1080,1080,1,5);
            var fx=l.property("ADBE Effect Parade").addProperty(id);
            if(fx.numProperties<35)throw Error("Requires GlyphFlow 0.2.0");
            fx(2).setValue(76);fx(3).setValue(76);fx(5).setValue([540,540]);
            fx(6).setValue(100);fx(7).setValue(100);
            fx(30).setValue(map.index);fx(31).setValue(channel);fx(33).setValue(mix);
            if(atlas)fx(34).setValue(a.index);
            else if(channel===1&&mix===0){
                fx(32).setValueAtTime(0,0);fx(32).setValueAtTime(1.5,100);
                fx(32).setValueAtTime(3.5,100);fx(32).setValueAtTime(5,0);
            }
            l.selected=true;
            return c;
        }
        var main=create("01  聚成文字",1,0,false);
        create("02  继承图层颜色",1,100,false);
        create("03  亮度分布",2,30,false);
        create("04  自定义图集",1,0,true);
        main.openInViewer();main.time=2;
    }finally{app.endUndoGroup();}
})();
