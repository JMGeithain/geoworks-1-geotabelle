.8086
DGROUP GROUP _DATA
CodeOne SEGMENT WORD PUBLIC 'CODE'
ASSUME CS:CodeOne, DS:DGROUP
PUBLIC _probe_entry
_probe_entry PROC FAR
 mov ax,DGROUP
 mov ds,ax
 mov word ptr _probe_word,5
 call dword ptr _probe_ptr
 add word ptr _probe_word,ax
 call far ptr _probe_third
 add ax,word ptr _probe_word
 retf
_probe_entry ENDP
 db 32000 DUP (090h)
CodeOne ENDS
CodeTwo SEGMENT WORD PUBLIC 'CODE'
ASSUME CS:CodeTwo
PUBLIC _probe_second
_probe_second PROC FAR
 mov ax,01234h
 retf
_probe_second ENDP
 db 32000 DUP (090h)
CodeTwo ENDS
CodeThree SEGMENT WORD PUBLIC 'CODE'
ASSUME CS:CodeThree
PUBLIC _probe_third
_probe_third PROC FAR
 mov ax,02345h
 retf
_probe_third ENDP
 db 32000 DUP (090h)
CodeThree ENDS
_DATA SEGMENT WORD PUBLIC 'DATA'
PUBLIC _probe_word, _probe_ptr
_probe_word DW 0
_probe_ptr DW OFFSET _probe_second, SEG _probe_second
_DATA ENDS
END _probe_entry
