#!/usr/bin/env python3
"""Build a real PC/GEOS 1.x native process bridge to the C16 spreadsheet core.

The MZ is only an assembler container. Native import/resource fixups are packed
into GEOSHEET.GEO; no DOS application or modern GEOS object ABI is used.
"""
from pathlib import Path
import argparse, json, re, struct, subprocess, importlib.util
from build_native_scaffold import pack
ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--diagnostic-clipboard',action='store_true',help='Private colored-phase clipboard probe; not a release build.')
parser.add_argument('--diagnostic-clipboard-rectangle',action='store_true',help='Private clipboard probe recording only a blue rectangle; not a release build.')
parser.add_argument('--diagnostic-read',action='store_true',help='Private colored-phase native document read probe; not a release build.')
parser.add_argument('--output',type=Path)
args=parser.parse_args()
output=args.output or (HERE/'diagnostics/read-phases/GEOSHEET.GEO' if args.diagnostic_read else HERE/'diagnostics/clipboard-rectangle/GEOSHEET.GEO' if args.diagnostic_clipboard_rectangle else HERE/'diagnostics/clipboard-phases/GEOSHEET.GEO' if args.diagnostic_clipboard else HERE/'GEOTAB.GEO')
output.parent.mkdir(parents=True,exist_ok=True)
build_dir=output.parent
manifest=json.loads((ROOT/'spreadsheet/toolchain/app-resources/c-resources.json').read_text())
symbols=manifest['symbols']
# Native globals. Reserve room for additional native UI command methods; the
# application state itself remains in a separate locked heap block.
NATIVE_GLOBALS = {
 'Window':0x300, 'GState':0x302, 'ReadResult':0x304, 'StateSeg':0x306, 'StateHandle':0x308, 'NeedsPaint':0x30a,
 'DFSeen':0x30c, 'DFCount':0x30e,
 'Host':0x310, 'Painter':0x350, 'DocHandle':0x390, 'DocChunk':0x392,
 'Dirty':0x394, 'FileFormat':0x396, 'Records':0x3a0, 'Filename':0x480,
 'ClipFile':0x400, 'ClipBlock':0x402, 'ClipHeader':0x404, 'ClipLock':0x406,
 'ClipWidth':0x408, 'ClipHeight':0x40a, 'ClipOwner':0x40c, 'ClipOldState':0x40e,
 'ReadActive':0x410,
 # GeoTabelle info dialog: open flag and width of its view while painting.
 'InfoActive':0x412, 'InfoW':0x414,
 # GeoTabelle printing (PrintControl of the spool library, as in Notizblock).
 'PrintPC':0x416, 'PrintPCC':0x418, 'PrintGS':0x41a, 'PrintML':0x41c, 'PrintMT':0x41e,
 'PrintPPW':0x420, 'PrintPPH':0x422, 'PrintW':0x424, 'PrintH':0x426, 'PrintN':0x428,
 'PrintK':0x42a, 'PrintOld':0x42c, 'PrintRange':0x42e,
}
constants=''.join(f'{name} equ 0{offset:04x}h\n' for name,offset in NATIVE_GLOBALS.items())
# GeoTabelle info dialog (objects/native_toolbar.py INFO_HANDLES) and logo.
constants+='INFO_DIALOG equ 02a0h\nINFO_LOGO_Y equ 76\nPRINT_CONTROL equ 02c0h\n'
# All public method entries are recorded by an offset table at the start of R2.
methods=[(0xA01,'OpenApp'),(0xA03,'CloseApp'),(4,'Attach'),(0x57,'ViewClosed'),(0x49,'Exposed'),
 (0xC3,'StartSelect'),(0xC4,'EndSelect'),(0x79,'MouseButton'),(0xC9,'StartSelect'),(0xCA,'EndSelect'),(0x7A,'Pointer'),(0x7B,'KeyChar'),
 (0xC00,'FileOpen'),(0xC01,'InfoOpen'),(0xC02,'InfoClose'),(0xC03,'FileOpen'),
 (0xC04,'FileExport'),(0xC05,'FileClose'),(0xC06,'BarChart'),(0xC07,'LineChart'),
 (0x123,'DocNew'),(0x124,'DocRead'),(0x125,'DocWrite'),(0x128,'DocNames'),
 (0x129,'DocSave'),(0x12A,'DocNoop'),(0x12B,'DocRead'),(0x12C,'DocClosed'),(0x12D,'DocClosed')]
text=(HERE/'bridge.asm.in').read_text()
if args.diagnostic_clipboard_rectangle:
 # Keep the VM/header/register sequence, internal copy and dimensions exactly
 # as production. Replace only the recording painter with one native primitive.
 start=text.index(' push ds\n pop es\n push ds\n mov ax,Painter\n push ax\n @STATE\n @CD\n @P(6)\n @C(app_paint_selection)',text.index('ClipboardGraphic proc near'))
 end=text.index(' @P(7)',start)
 text=text[:start]+''' mov ax,1
 @K(355)
 mov ax,0
 mov bx,0
 mov cx,15
 mov dx,15
 @K(336)
'''+text[end:]
if args.diagnostic_clipboard or args.diagnostic_read:
 text+='''
NativeDiagPhase proc near
 pushf
 @SAVE
 push ax
 @ND
 mov di,[Window]
 or di,di
 jz native_diag_no_window
 @K(211)
 pop ax
 @K(355)
 mov ax,4
 mov bx,4
 mov cx,11
 mov dx,11
 @K(336)
 @K(212)
 jmp native_diag_done
native_diag_no_window:
 pop ax
native_diag_done:
 @RESTORE
 popf
 ret
NativeDiagPhase endp
'''
if args.diagnostic_read:
 text+='''
NativeDiagReadPhase proc near
 pushf
 @SAVE
 push ax
 @ND
 cmp word ptr [ReadActive],0
 pop ax
 je native_diag_read_done
 call NativeDiagPhase
native_diag_read_done:
 @RESTORE
 popf
 ret
NativeDiagReadPhase endp
'''
text=re.sub(r'@P\((\d+)\)',lambda m:('push ax\n mov ax,'+m.group(1)+'\n call NativeDiagPhase\n pop ax') if args.diagnostic_clipboard else '',text)
text=re.sub(r'@R\((\d+)\)',lambda m:('push ax\n mov ax,'+m.group(1)+'\n call NativeDiagPhase\n pop ax') if args.diagnostic_read else '',text)
text=text.replace('@READRESULT','pop ax\n mov [ReadResult],ax\n push ax' if args.diagnostic_read else '')
text=text.replace('@READBEGIN','mov word ptr [ReadActive],1' if args.diagnostic_read else '')
text=text.replace('@READEND','mov word ptr [ReadActive],0' if args.diagnostic_read else '')
text=re.sub(r'@A\((\d+)\)',lambda m:('push ax\n mov ax,'+m.group(1)+'\n call NativeDiagReadPhase\n pop ax') if args.diagnostic_read else '',text)
# Native menu/toolbar actions share one C controller dispatch. Keep chart and
# format command values explicit, independent of their native method numbers.
commands = [(0xc08,'EditCell',1),(0xc09,'ClearCells',2),
 (0xc0b,'CutCells',4),(0xc0c,'PasteCells',5),(0xc0d,'UndoCells',6),
 (0xc0e,'SelectAllCells',7),(0xc10,'HorizontalBarChart',12),
 (0xc11,'PieChart',13),(0xc12,'AreaChart',14),(0xc13,'ScatterChart',15),
 (0xc14,'StackedColumnChart',16),(0xc20,'FormatGeneral',20),
 (0xc21,'FormatFixed',21),(0xc22,'FormatPercent',22),(0xc23,'FormatCurrency',23),
 (0xc24,'FormatScientific',24),(0xc25,'AlignLeft',30),(0xc26,'AlignCenter',31),
 (0xc27,'AlignRight',32),(0xc28,'StyleBold',33),(0xc29,'StyleItalic',34),
 (0xc2a,'StyleUnderline',35)]
for method,name,command in commands:
 methods.append((method,name))
 # Cut records the external clipboard before clearing the selected cells.
 target='CutEvent' if command==4 else 'CommandEvent'
 text += f'\n{name} proc far\n mov ax,{command}\n jmp {target}\n{name} endp\n'
methods.append((0xc0a,'CopyGraphic'))
for i,(family,font) in enumerate([('Roman',0x1000),('Sans',0x1200),('Mono',0x1a00)]):
 for j,points in enumerate((10,12,14)):
  name=f'Font{family}{points}'
  methods.append((0xc30+i*3+j,name))
  text += f'\n{name} proc far\n mov ax,{font}\n mov bx,{points}\n jmp FontEvent\n{name} endp\n'
for method,name,value,target in [(0xc39,'ColumnNarrow',8,'ColumnWidthEvent'),
 (0xc3a,'ColumnNormal',12,'ColumnWidthEvent'),(0xc3b,'ColumnWide',20,'ColumnWidthEvent'),
 (0xc3c,'BordersOn',1,'BordersEvent'),(0xc3d,'BordersOff',0,'BordersEvent')]:
 methods.append((method,name))
 text += f'\n{name} proc far\n mov ax,{value}\n jmp {target}\n{name} endp\n'
for method,name,width,height in [(0xc40,'PageLetterPortrait',612,792),
 (0xc41,'PageLetterLandscape',792,612),(0xc42,'PageA4Portrait',595,842),
 (0xc43,'PageA4Landscape',842,595)]:
 methods.append((method,name))
 text += f'\n{name} proc far\n mov ax,{width}\n mov bx,{height}\n jmp PageEvent\n{name} endp\n'
methods.append((0xc3e,'RangeApply'))
methods.append((0xc44,'PrintEvent'))
# Let the assembler resolve exact operand offsets. Searching for marker byte
# patterns in arbitrary machine code can mistake an instruction displacement
# followed by MOV AX,FFFF for an actual far-call relocation.
fixups=[]
def fixup_label(info,extra=0):
 label='NativeFixup%04d'%len(fixups)
 fixups.append((info,extra,label))
 return label+' label word\n '
def replace(m):
 kind,arg=m.groups()
 if kind=='K': return 'db 09ah\n '+fixup_label(0)+'dw '+str(int(arg,0))+',0'
 if kind=='U': return 'db 09ah\n '+fixup_label(0x14)+'dw '+str(int(arg,0))+',0'
 if kind=='C':
  symbol=symbols['_'+arg]
  return 'call CAbiDirection\n db 09ah\n dw '+str(symbol['offset'])+'\n '+fixup_label(0x22)+'dw '+str(symbol['resource'])
 raise ValueError(kind)
text=re.sub(r'@(K|U|C)\(([^)]+)\)',replace,text)
text=text.replace('@SAVE','push ax\n push bx\n push cx\n push dx\n push si\n push di\n push bp\n push ds\n push es')
text=text.replace('@RESTORE','pop es\n pop ds\n pop bp\n pop di\n pop si\n pop dx\n pop cx\n pop bx\n pop ax\n call CAbiDirection')
text=re.sub('@ND',lambda m:'db 0b8h\n '+fixup_label(0x22)+'dw 1\n mov ds,ax',text)
text=re.sub('@CD',lambda m:'db 0b8h\n '+fixup_label(0x22)+'dw 12\n mov ds,ax',text)
text=text.replace('@STATE','push word ptr es:[StateSeg]\n xor ax,ax\n push ax')
text=re.sub(r'(?m)^ push ([0-9]+)$', lambda m: ' db 068h\n dw '+m.group(1), text)
metadata='\nNativeFixupTable label word\n'+''.join(' db %d,%d\n dw %s\n'%(info,extra,label) for info,extra,label in fixups)
metadata+=' dw NativeFixupTable,%d,04753h,05846h\n'%len(fixups)
# JME spiral logo 72 x 72, 4 bit with mask (from Zeichensatz Tabelle,
# tools/make_logo.py <- gtsaboutlogo.goh of FreeGEOS Test), drawn by GrDrawBitmap.
logo=(HERE/'jme_logo.bin').read_bytes()
text+='\nInfoLogo label byte\n'+''.join(' db '+','.join('0%02xh'%b for b in logo[i:i+16])+'\n' for i in range(0,len(logo),16))
text='BridgeCode segment resource\n'+constants+'dw '+','.join(name for msg,name in methods)+'\n'+text+metadata+'\nBridgeCode ends\nend\n'
asm=build_dir/'bridge.asm';asm.write_text(text)
runner=[str(ROOT/'pm-backport/toolchain-research/qemu-i386-static'),'-L',str(ROOT/'spreadsheet/toolchain/sysroot')]
subprocess.run(runner+[str(ROOT/'spreadsheet/toolchain/bin/esp'),'-2','-G','1','-o',str(build_dir/'bridge.obj'),str(asm)],check=True)
subprocess.run(runner+[str(ROOT/'spreadsheet/toolchain/bin/glue'),'-Oe','-o',str(build_dir/'bridge.exe'),str(build_dir/'bridge.obj')],check=True)
mz=(build_dir/'bridge.exe').read_bytes(); header=struct.unpack_from('<H',mz,8)[0]*16
linked=mz[header:]
table_start,fixup_count,signature0,signature1=struct.unpack_from('<4H',linked,len(linked)-8)
assert (signature0,signature1)==(0x4753,0x5846),'Missing assembler fixup footer'
assert fixup_count==len(fixups)
assert table_start+fixup_count*4+8==len(linked),'Invalid assembler fixup table bounds'
code=bytearray(linked[:table_start]);relocs=[]
for i in range(fixup_count):
 info,extra,pos=struct.unpack_from('<BBH',linked,table_start+i*4)
 assert pos+2<=len(code)
 if info in (0,0x14):
  assert pos>0 and code[pos-1]==0x9a,'Call relocation is not an operand'
  assert pos+4<=len(code) and struct.unpack_from('<H',code,pos+2)[0]==0
 relocs.append({'info':info,'extra':extra,'offset':pos})
assert len({r['offset'] for r in relocs})==len(relocs),'Duplicate native fixup'
entries=[(msg,struct.unpack_from('<H',code,i*2)[0]) for i,(msg,name) in enumerate(methods)]
extras=[]
for resource in manifest['resources']:
 extras.append(dict(resource,data=(ROOT/f"spreadsheet/toolchain/app-resources/resource-{resource['resource']}.bin").read_bytes()))
objects=HERE/'objects/document-process-scaffold'
extras.append({'resource':13,'flags':0x041a,'data':(objects/'DOCUMENT.bin').read_bytes(),'relocations':[{'info':0x23,'extra':0,'offset':0}]})
extras.sort(key=lambda resource:resource['resource'])
object_resources={n:((objects/name).read_bytes(),struct.pack('<BBH',0x23,0,0)) for n,name in [(3,'INTERFACE.bin'),(4,'APP.bin')]}
icons=HERE/'objects/icon-proposal'
icon_manifest=json.loads((icons/'icon-proposal.json').read_text())
for icon in icon_manifest['resources']:
 records=b''.join(struct.pack('<BBH',r['info'],r.get('extra',0),r['offset']) for r in icon['relocations'])
 object_resources[icon['resource']]=((icons/icon['filename']).read_bytes(),records)
result=pack(output,bytes(code),relocs,entries,data_size=0x600,stack_size=32768,globals_start=0x300,
 object_resources=object_resources,long_name='GeoTabelle',permanent_name='geotabel',token=b'GTAB',extra_resources=extras,
 # C stores physical CS:offset callback pointers into R2. It must remain at
 # that segment for their complete lifetime, including while deactivated.
 code_flags=0x0a80,release=(1,3,0,0),
 extra_imports=[('spool',0x4000,(613,0))])
result.update(scope='Native spreadsheet process with C16 engine, input, drawing, native document callbacks',
 bridge_code_bytes=len(code),c_code_bytes=sum(len(r['data']) for r in extras if r.get('role')=='C_CODE'),
 c_data_bytes=sum(len(r['data']) for r in extras if r.get('role')=='C_DATA'),
 c_source_mz_sha256=manifest['mz_sha256'],native_globals=NATIVE_GLOBALS,
 bridge_resource_flags=0x0a80,
 icon_source=icon_manifest['source'],icon_source_sha256=icon_manifest['source_sha256'])
if args.diagnostic_clipboard:
 result['diagnostic']='Private clipboard colored-phase probe; not a release build.'
if args.diagnostic_clipboard_rectangle:
 result['diagnostic']='Private rectangle-only clipboard recording probe; not a release build.'
if args.diagnostic_read:
 result['diagnostic']='Private read/allocator/stream colored-phase probe; not a release build.'
output.with_suffix('.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k not in ('imports','process_class')},indent=2))
