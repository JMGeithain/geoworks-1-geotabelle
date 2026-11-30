.8086
DGROUP GROUP _DATA
_TEXT SEGMENT WORD PUBLIC 'CODE'
ASSUME CS:_TEXT, DS:DGROUP
PUBLIC _fltused_, _big_code_, F8OverFlow, F8UnderFlow, F8DivZero, __fdiv_m64r
_fltused_ LABEL BYTE
_big_code_ LABEL BYTE
F8UnderFlow PROC FAR
 xor ax,ax
 xor bx,bx
 xor cx,cx
 xor dx,dx
 retf
F8UnderFlow ENDP
F8OverFlow PROC FAR
 and ax,8000h
 or ax,7ff0h
 xor bx,bx
 xor cx,cx
 xor dx,dx
 retf
F8OverFlow ENDP
F8DivZero PROC FAR
 jmp F8OverFlow
F8DivZero ENDP
__fdiv_m64r PROC FAR
 retf
__fdiv_m64r ENDP
_TEXT ENDS
_DATA SEGMENT WORD PUBLIC 'DATA'
PUBLIC __8087, __real87, __chipbug
__8087 DB 0
__real87 DB 0
__chipbug DB 0
_DATA ENDS
END
