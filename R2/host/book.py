from pathlib import Path
import fitz, math, re, os, tempfile
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'docs'/'references'/'AutoKey_Lite_Tu_BLE_den_chia_khoa_so.pdf'
src=fitz.open(ROOT/'docs/references/Smart_Car_Access_Tai_lieu_day_du.pdf')
D=fitz.open()
W,H=595.28,841.89
X,R=44,551
CW=R-X
def C(s): return tuple(int(s[i:i+2],16)/255 for i in [0,2,4])
ink=C('182D32');mut=C('415B60');green=C('08695F');night=C('123B3D');light=C('E7F3EE');gold=C('8B501F');sand=C('FBF1DF');rule=C('BDD0C9');white=(1,1,1);paper=C('FCFCF9')
paths={k:'C:/Windows/Fonts/'+v for k,v in dict(reg='segoeui.ttf',bold='segoeuib.ttf',ser='cambria.ttc',mono='consola.ttf').items()}
F={k:fitz.Font(fontfile=v) for k,v in paths.items()}
links=[];metrics=[];page=None;lay=None
chars={style:{} for style in F}
def width(t,s,sty='reg'):return F[sty].text_length(t,fontsize=s)
def txt(x,y,t,s=12,sty='reg',color=ink,align='left'):
    if not lay:return
    for ch in t:
        glyph=F[sty].has_glyph(ord(ch))
        assert glyph, (sty,repr(ch),t)
        chars[sty][glyph]=min(ord(ch),chars[sty].get(glyph,0x10ffff))
    if align=='center':x-=width(t,s,sty)/2
    if align=='right':x-=width(t,s,sty)
    page.insert_text((x,y),t,fontname='aut'+sty,fontfile=paths[sty],fontsize=s,color=color)
def rect(x,y,w,h,fill,stroke=None):
    if lay:page.draw_rect(fitz.Rect(x,y,x+w,y+h),color=stroke,fill=fill,width=.7)
def line(x,y,xx,yy,col=rule,w=.65):
    if lay:page.draw_line((x,y),(xx,yy),color=col,width=w)
def circ(x,y,r,fill,stroke=None):
    if lay:page.draw_circle((x,y),r,color=stroke,fill=fill,width=1)
def arrow(x,y,xx,yy,col=green):
    line(x,y,xx,yy,col,1.2);a=math.atan2(yy-y,xx-x)
    for delta in (-.52,.52):line(xx,yy,xx-6*math.cos(a+delta),yy-6*math.sin(a+delta),col,1.2)
def wrap(t,maxw,s,sty):
    out=[]
    for para in str(t).split('\n'):
        buf=''
        for word in para.split(' '):
            if not word:continue
            candidate=(buf+' '+word).strip()
            if width(candidate,s,sty)<=maxw:buf=candidate;continue
            if buf:out.append(buf);buf=''
            if width(word,s,sty)>maxw:
                for ch in word:
                    if width(buf+ch,s,sty)>maxw:out.append(buf);buf=''
                    buf+=ch
            else:buf=word
        out.append(buf)
    return out
def para(x,y,t,w,s,sty='reg',col=ink,lh=None):
    lead=lh or s*1.43
    lines=wrap(t,w,s,sty)
    for n,ln in enumerate(lines):txt(x,y+s+n*lead,ln,s,sty,col)
    return len(lines)*lead
def link(x,y,w,h,kind,target):
    if lay:links.append((page.number,fitz.Rect(x,y,x+w,y+h),kind,target))
def graph(y,actors,rows,s):
    # messages use whole lines above arrows
    side=13;gap=5;cell=(CW-2*side)/len(actors);xx=[X+side+cell*(i+.5) for i in range(len(actors))]
    rowh=29;h=38+len(rows)*rowh
    rect(X,y,CW,h,light)
    for i,a in enumerate(actors):
        txt(xx[i],y+18,a,s*.85,'bold',green,'center');line(xx[i],y+23,xx[i],y+h-6,rule,1)
    for j,(a,b,label) in enumerate(rows):
        yy=y+42+j*rowh
        labelsize=min(s*.86,(abs(xx[a]-xx[b])-10)/max(1,width(label,1,'reg')))
        assert labelsize>=6.6,(label,labelsize)
        txt((xx[a]+xx[b])/2,yy-1,label,labelsize,'reg',ink,'center')
        arrow(xx[a],yy+5,xx[b],yy+5)
    return h
def table(y,heads,rows,ratios,s):
    pos=[X];total=sum(ratios)
    for ratio in ratios:pos.append(pos[-1]+CW*ratio/total)
    for i,row in enumerate([heads]+rows):
        font=s*.9;lead=font*1.38; p=8
        heights=[len(wrap(v,pos[c+1]-pos[c]-2*p,font,'bold' if i==0 or c==0 else 'reg'))*lead for c,v in enumerate(row)]
        h=max(heights)+11
        rect(X,y,CW,h,night if i==0 else (white if i%2 else light))
        for c,v in enumerate(row):
            para(pos[c]+p,y+4,v,pos[c+1]-pos[c]-2*p,font,'bold' if i==0 or c==0 else 'reg',white if i==0 else ink,lead)
        line(X,y+h,R,y+h,rule,.5);y+=h
    return y
def pic(y,num,title,body,s):
    h=117;w=208
    if lay:
        pix=src[num-1].get_pixmap(matrix=fitz.Matrix(1.15,1.15),alpha=False)
        page.insert_image(fitz.Rect(X,y,X+w,y+h),stream=pix.tobytes('png'))
        page.draw_rect(fitz.Rect(X,y,X+w,y+h),color=rule,width=.7)
    link(X,y,w,h,'slide',num)
    xx=X+w+16
    txt(xx,y+12,'ĐỐI CHIẾU HÌNH  /  HELLA '+str(num),s*.72,'bold',green)
    yy=y+21
    yy+=para(xx,yy,title,CW-w-16,s,'bold',ink)+4
    yy+=para(xx,yy,body,CW-w-16,s*.91,'reg',mut)
    return max(y+h,yy)
def block(y,b,s):
    typ,*d=b
    if typ=='p':return y+para(X,y,d[0],CW,s)+7
    if typ=='h':return y+para(X,y,d[0],CW,s+3,'bold',green)+1
    if typ=='table':return table(y,*d,s)+10
    if typ=='seq':return y+graph(y,*d,s)+11
    if typ=='pic':return pic(y,*d,s)+13
    if typ=='call':
        title,body=d
        h=15+len(wrap(title,CW-27,s,'bold'))*s*1.43+len(wrap(body,CW-27,s,'reg'))*s*1.43+7
        rect(X,y,CW,h,sand);rect(X,y,3,h,gold)
        yy=y+8;yy+=para(X+13,yy,title,CW-27,s,'bold',gold)+1
        para(X+13,yy,body,CW-27,s,'reg',ink)
        return y+h+10
    if typ=='code':
        title,lines=d;font=s*.84; lead=font*1.47
        h=33+len(lines)*lead
        rect(X,y,CW,h,night)
        txt(X+12,y+16,title,s*.79,'bold',C('AFDBCA'))
        for j,t in enumerate(lines):
            assert width(t,font,'mono')<CW-24,(t,width(t,font,'mono'))
            txt(X+12,y+33+j*lead,t,font,'mono',white)
        return y+h+11
    if typ=='step':
        tag,title,body=d; size=s
        h=para(X+36,y,title,CW-36,size,'bold',ink)
        circ(X+13,y+9,10,green);txt(X+13,y+12.3,tag,8.8,'bold',white,'center')
        return y+h+para(X+36,y+h,body,CW-36,size,'reg',mut)+8
    if typ=='nav':
        n,title,sub=d; yy=y+5; txt(X,yy+13,str(n).zfill(2),s,'bold',green)
        hh=para(X+38,yy,title,CW-43,s,'bold',ink);hh+=para(X+38,yy+hh,sub,CW-43,s*.92,'reg',mut)
        line(X,yy+hh+6,R,yy+hh+6);link(X,y,CW,hh+10,'inside',n)
        return yy+hh+10
    if typ=='url':
        title,url=d;yy=y+para(X,y,title,CW,s,'bold',green);link(X,y,CW,yy-y,'uri',url)
        return yy+5
    if typ=='jump':
        n,title=d
        h=para(X,y,title,CW,s*.85,'bold',green)
        link(X,y,CW,h,'inside',n)
        return y+h+5
    raise RuntimeError(typ)
def hardware(y):
    # Own simplified silhouettes. Connecting lines have labelled interfaces.
    x0=[112,297,477]
    rect(X,y,CW,132,light)
    rect(98,y+39,29,47,white,green);rect(101,y+43,23,32,light,green);circ(112,y+80,1.7,green)
    rect(278,y+43,37,32,white,green)
    for j in range(5):
        for yy in [y+40,y+78]:line(282+7*j,yy-3,282+7*j,yy+3,green,1.4)
    txt(296,y+64,'MCU',8,'bold',green,'center')
    circ(477,y+54,12,white,green);line(471,y+65,471,y+79,green,1.5);line(483,y+65,483,y+83,green,1.5)
    for a,b,t in [(135,271,'BLE / NFC'),(323,457,'CAN')]:
        arrow(a,y+61,b,y+61);txt((a+b)/2,y+53,t,9,'bold',green,'center')
    for xx,label,mini in zip(x0,['Điện thoại','Access ECU','Body ECU + LED'],['Gửi yêu cầu','Xét quyền','Thực hiện']):
        txt(xx,y+99,label,12.3,'bold',ink,'center');txt(xx,y+115,mini,10.4,'reg',mut,'center')
def cover():
    global page,lay
    lay=True;page=D.new_page(width=W,height=H);rect(0,0,W,H,paper)
    rect(0,0,W,12,green);txt(X,68,'AUTOKEY LITE  /  SỔ TAY THỰC HÀNH R2',11.5,'bold',green)
    txt(X,149,'Từ BLE đến',48,'ser',ink);txt(X,208,'chìa khóa số',51,'ser',ink)
    para(X,239,'Theo một lần bấm mở khóa, từ điện thoại qua hai bộ điều khiển đến chiếc đèn LED.',CW,19,'reg',mut)
    hardware(328)
    yy=492
    for t,b in [('Hiểu hệ thống','Lần theo một lần bấm, tìm đúng hàm và gọi tên thiết bị có bằng chứng rằng đèn đã đổi.'),('Đối chiếu CCC','Đọc bản đồ đặc tả, phân biệt khóa của Owner với chứng chỉ hãng và giải thích chính xác phần R2 đã kiểm.'),('Tập dẫn nhóm','Giao việc cho bốn nhóm kỹ thuật, điều tra một lỗi và tự chủ trì buổi duyệt demo bằng log thay vì phỏng đoán.')]:
        para(X,yy,t,104,12,'bold',green);hh=para(X+111,yy,b,CW-111,12.8);yy+=hh+14
    line(X,756,R,756);txt(X,781,'Đối chiếu workshop FORVIA HELLA và mã nguồn AutoKey Lite',10,'reg',mut)
    txt(R,781,'Bản workshop · 04.12.2026',9.5,'bold',green,'right');link(X,706,CW,36,'inside',2);txt(X,730,'Mở mục lục  →',12,'bold',green)
def render(n,item):
    global page,lay
    cat,title,deck,blocks,slide,foot=item
    page=D.new_page(width=W,height=H);lay=True;rect(0,0,W,H,paper)
    txt(X,39,'AUTOKEY LITE    /    '+cat.upper(),9,'bold',green)
    txt(R,39,str(n).zfill(2),11,'bold',green,'right');line(X,52,R,52,rule)
    size=min(30,30*(CW/max(CW,width(title,30,'ser'))))
    assert size>=17,title
    txt(X,95,title,size,'ser');start=109+para(X,109,deck,CW,14,'reg',mut)+15
    for size in [13.4,13,12.6,12.2,11.8,11.4,11,10.6]:
        lay=False;y=start
        for b in blocks:y=block(y,b,size)
        if y<=740:break
    if y>749:raise ValueError((n,title,y))
    lay=True;y=start
    for b in blocks:y=block(y,b,size)
    metrics.append((n,round(y),size))
    line(X,752,R,752)
    bottom=760
    if slide:
        lbl='HELLA  /  PDF TRANG'
        txt(X,bottom+11,lbl,9,'bold',green);xx=X+width(lbl,9,'bold')+7
        for a in slide:
            number=str(a);ww=width(number,9,'bold')
            txt(xx,bottom+11,number,9,'bold',green)
            link(xx-3,bottom-1,ww+6,17,'slide',a);xx+=ww+12
        bottom+=16
    para(X,bottom,foot,CW,9.7,'reg',mut)
    txt(X,821,'Mục lục',8.8,'bold',green);link(X,809,57,19,'inside',2)
    txt(R,821,'AutoKey Lite R2   /   '+str(n),8.8,'reg',mut,'right')
def finish(data,output):
    cover()
    for n,item in enumerate(data,2):render(n,item)
    for idx,box,kind,target in links:
        p=D[idx]; d={'from':box}
        if kind=='slide':d.update(kind=fitz.LINK_GOTOR,file='Smart_Car_Access_Tai_lieu_day_du.pdf',page=target-1,to=fitz.Point(0,0))
        elif kind=='inside':d.update(kind=fitz.LINK_GOTO,page=target-1,to=fitz.Point(0,0))
        elif kind=='uri':d.update(kind=fitz.LINK_URI,uri=target)
        p.insert_link(d)
    toc=[[1,'Từ BLE đến chìa khóa số',1]]+[[1,x[1],i] for i,x in enumerate(data,2)]
    D.set_toc(toc)
    D.set_metadata(dict(title='AutoKey Lite R2 · Từ BLE đến chìa khóa số',author='AutoKey Lite · Tài liệu học tập của dự án',subject='Bài đọc, sơ đồ và lộ trình triển khai mô hình hai ECU',keywords='BLE, CAN, SPAKE2+, NFC HCE, Android, FORVIA HELLA, STM32'))
    D.subset_fonts()
    # The system fonts have aliases for common glyphs such as hyphens and spaces.
    # Map each drawn CID to the character typed so paths and code copy verbatim.
    for xref,_,_,_,resource,_,*other in {entry for p in D for entry in p.get_fonts()}:
        sty=resource.removeprefix('aut');mapping=sorted(chars[sty].items())
        lines=['/CIDInit /ProcSet findresource begin','12 dict begin','begincmap',
               '/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def',
               '/CMapName /AutoKeyText def','/CMapType 2 def','1 begincodespacerange','<0000> <FFFF>','endcodespacerange']
        for i in range(0,len(mapping),80):
            group=mapping[i:i+80];lines.append(str(len(group))+' beginbfchar')
            lines.extend('<%04X> <%04X>' % pair for pair in group);lines.append('endbfchar')
        lines.extend(['endcmap','CMapName currentdict /CMap defineresource pop','end','end'])
        _,ref=D.xref_get_key(xref,'ToUnicode')
        D.update_stream(int(ref.split()[0]),chr(10).join(lines).encode('ascii'))
    D.save(output,garbage=4,deflate=True)

# Source of the booklet and the workshop slide references.
def read_pages():
    raw=(ROOT/'docs/guides/KIEM_CHUNG_R2.md').read_text('utf8')
    chapters=[]
    for section in re.split(r'^## ',raw,flags=re.M)[1:]:
        rows=iter(section.strip().splitlines());title=next(rows)
        lines=[l.strip() for l in rows if l.strip()]
        slides=[]
        if lines[0].startswith('<!--'):
            slides=list(map(int,re.findall(r'\d+',lines.pop(0))))
        deck=lines.pop(0)
        main=[];i=0
        while i<len(lines):
            l=lines[i];i+=1
            if l.startswith('|'):
                table=[l]
                while i<len(lines) and lines[i].startswith('|'):table.append(lines[i]);i+=1
                cells=lambda row:[s.strip() for s in row.strip('|').split('|')]
                heads=cells(table[0]);values=list(map(cells,table[2:]));ratios={2:[1.1,2.1],3:[.86,1.58,1.65],4:[.63,1.1,1.12,1.55]}[len(heads)]
                main.append(('table',heads,values,ratios))
            elif l.startswith('```'):
                vals=[]
                while lines[i]!='```':vals.append(lines[i]);i+=1
                i+=1
                if l.endswith('sequence'):
                    actors=[v.strip() for v in vals.pop(0).split('|')];edges=[]
                    for row in vals:
                        index,txt=row.split('|');a,b=map(int,index.strip().split('>'));edges.append((a,b,txt.strip()))
                    main.append(('seq',actors,edges))
                else:
                    code=[]
                    for row in vals:
                        while len(row)>73:
                            k=row.rfind(' ',0,72)
                            if k<7:break
                            code.append(row[:k]+('' if row.startswith('#') else ' `'));row='  '+row[k:].lstrip()
                        code.append(row)
                    main.append(('code','PowerShell',code))
            elif l.startswith('<!-- pic'):
                n,h,txt=[v.strip() for v in l[9:-3].split('|')]
                main.append(('pic',int(n),h,txt))
            elif l.startswith('> '):
                h,txt=l[2:].split(' — ',1);main.append(('call',h,txt))
            elif l.startswith('['):
                label,url=l[1:-1].split('](',1);main.append(('url',label,url))
            else:main.append(('p',l))
        chapters.append(('Workshop R2',title,deck,main,slides,'Hướng dẫn và lệnh có thể sao chép trong docs/guides/KIEM_CHUNG_R2.md.'))
    entries=[('nav',3,'Hiểu hệ thống và đối chiếu CCC','Bắt đầu từ đèn LED, tìm đúng bộ phận, hiểu nơi giữ khóa.')]
    for idx,label,sub in [(4,'Đối chiếu năm luồng','So bản ban đầu với các bước trong workshop.'),(7,'Pair, Connect và Use','Từ mã hãng đến phản hồi Body.'),(11,'Ghép và dùng NFC','Hai lần chạm để đăng ký; một lần chạm để mở.'),(13,'Chia và thu hồi','Theo một quyền Friend từ lời mời đến xác nhận trên ECU.'),(16,'Chạy trên Windows','Bộ kiểm thử, dịch vụ hãng, firmware và bàn thử.'),(20,'Đọc kết quả và tự duyệt','Biên bản, Channel Sounding và bài tập phỏng vấn.')]:
        entries.append(('nav',idx,label,sub))
    pages=[('Hướng dẫn đọc','Mục lục','Chọn một mục bên dưới. Để luyện phỏng vấn, hãy trả lời câu tự kiểm trước khi mở mã.',entries,[],'Trong PDF, số trang HELLA ở chân trang dẫn tới cùng trang trong tài liệu workshop.')]+chapters
    return pages

pages=read_pages()
with tempfile.NamedTemporaryFile(suffix='.pdf',dir=OUT.parent,delete=False) as temp:
    candidate=Path(temp.name)
try:
    finish(pages,candidate)
    with fitz.open(candidate) as result:
        assert len(result)==len(pages)+1 and len(result.get_toc())==len(result)
        for page in result:
            content=page.get_text()
            assert len(content)>230 and "\ufffd" not in content,page.number
            for block in page.get_text("blocks"):
                assert block[0]>=0 and block[2]<=page.rect.width+1 and block[3]<=page.rect.height+1,page.number
    os.replace(candidate,OUT)
    print(f"{OUT.name}: {len(D)} pages")
finally:
    candidate.unlink(missing_ok=True)
