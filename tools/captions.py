from PIL import Image,ImageDraw,ImageFont
lines=[
("01    /    18:42      夜班记录","跳闸时，镜台偏了。窗外的引航灯也跟着灭了。"),
("02    /    18:46      高空连廊","隔着玻璃，还能看见对岸等着进港的船。"),
("03    /    18:51      分析室","检修员留下两片重叠的滤片，边缘还沾着盐。"),
("04    /    18:55      暗室","最后一束绿光，在挡板后面消失了。"),
("05    /    19:02      能源室","三路电源共用一座核心。港口还在等我们的白光。"),
("附页    /    实验台上的铅笔字","“女儿说，从船上看，实验室就是岸边第一颗星。”"),
("附页    /    样品柜交接单","“雾季前换过一批滤片。旧片留给下一班做对照。”"),
("01    /    WHITE LOCK","白光锁定  ·  核心升压"),
("02    /    REACTOR ONLINE","核心稳定  ·  主回路接通"),
("03    /    GRID RESTORED","沿岸引航灯依次亮起"),
("光 路 重 启","19:04    /    港口回信     “看见你们了。”"),
]
atlas=Image.new('RGBA',(1536,len(lines)*180))
d=ImageDraw.Draw(atlas)
def font(n,b=False):return ImageFont.truetype('C:/Windows/Fonts/msyh'+('bd' if b else '')+'.ttc',n)
for i,(head,body) in enumerate(lines):
 y=180*i
 d.text((768,y+47),head,font=font(48 if i==10 else 27,True),fill='#8ef2ed',anchor='mm')
 d.text((768,y+113),body,font=font(40 if i<7 else 41),fill='#f3f8ff',anchor='mm')
atlas.save('assets/records.png')
