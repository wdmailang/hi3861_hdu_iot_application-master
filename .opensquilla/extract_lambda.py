lines=open(r'D:\hi3861_hdu_iot_application-master\.opensquilla\disasm_main.txt',encoding='utf-16').read().splitlines()
cur=''
for l in lines:
    if l.startswith('  --- '):
        cur=l.strip()
    if any(k in cur for k in ['onNextClicked$6','onRightWheelBackwardClicked$10','onRightWheelBackwardClicked$9','onNextClicked$5']):
        print(l)
