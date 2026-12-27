
BuffSize EQU       1024                     ; velikost bufferu souboru

;DEBUG    EQU       1                        ; pęíznak testovacího módu

DELKOBR  EQU       (16*16/8)*4              ; délka jednoho obrázku

POCVECI  EQU       20                       ; poçet vłcí

LOK      EQU       1                        ; lokomotiva
LO1      EQU       LOK + 0                  ; lokomotiva VLEVO
LO2      EQU       LOK + 1                  ; lokomotiva NAHORU
LO3      EQU       LOK + 2                  ; lokomotiva VPRAVO
LO4      EQU       LOK + 3                  ; lokomotiva DOLŽ

LO5      EQU       LOK + 4                  ; lokomotiva VLEVO
LO6      EQU       LOK + 5                  ; lokomotiva NAHORU
LO7      EQU       LOK + 6                  ; lokomotiva VPRAVO
LO8      EQU       LOK + 7                  ; lokomotiva DOLŽ

LO9      EQU       LOK + 8                  ; lokomotiva VLEVO
LOA      EQU       LOK + 9                  ; lokomotiva NAHORU
LOB      EQU       LOK + 10                 ; lokomotiva VPRAVO
LOC      EQU       LOK + 11                 ; lokomotiva DOLŽ

SRAZKA   EQU       LOK+12                   ; sráĹka (10 fází)
SR1      EQU       SRAZKA+0
SR2      EQU       SRAZKA+1
SR3      EQU       SRAZKA+2
SR4      EQU       SRAZKA+3
SR5      EQU       SRAZKA+4
SR6      EQU       SRAZKA+5
SR7      EQU       SRAZKA+6
SR8      EQU       SRAZKA+7
SR9      EQU       SRAZKA+8
SRA      EQU       SRAZKA+9

ZED      EQU       SRAZKA+10                ; zeâ

VRA      EQU       ZED+1                    ; vrata (6 fází)

VAGONY   EQU       VRA+6                    ; vagony (kaĹdś vagon 4 smłry)

VECI     EQU       VAGONY + 4*POCVECI       ; vłci

;KRY      EQU       0  * 3 + VECI            ; 1: krystal
;KOR      EQU       1  * 3 + VECI            ; 2: koruna
;STO      EQU       2  * 3 + VECI            ; 3: strom
;JAB      EQU       3  * 3 + VECI            ; 4: jablko
;KRA      EQU       4  * 3 + VECI            ; 5: kráva
;TRE      EQU       5  * 3 + VECI            ; 6: tęeĘnł
;RYB      EQU       6  * 3 + VECI            ; 7: rybník
;ZIR      EQU       7  * 3 + VECI            ; 8: Ĺirafa
;ZMR      EQU       8  * 3 + VECI            ; 9: zmrzlina
;DOR      EQU       9  * 3 + VECI            ; 10: dort
;POC      EQU       10 * 3 + VECI            ; 11: poçítaç
;AUT      EQU       11 * 3 + VECI            ; 12: auto
;BAL      EQU       12 * 3 + VECI            ; 13: balón
;BUD      EQU       13 * 3 + VECI            ; 14: budík
;SLO      EQU       14 * 3 + VECI            ; 15: slon
;VIN      EQU       15 * 3 + VECI            ; 16: víno
;PEN      EQU       16 * 3 + VECI            ; 17: peníze
;LET      EQU       17 * 3 + VECI            ; 18: letadlo
;RZ1      EQU       18 * 3 + VECI            ; 19: ... rezerva 1
;RZ2      EQU       19 * 3 + VECI            ; 20: ... rezerva 2

Code     SEGMENT
         ASSUME    cs:Code,ds:Data

; ------ inicializace registrľ

Start:   mov       ax,SEG Data
         mov       ds,ax
         mov       ds:[SegmPSP],es          ; segment PSP

; ------ zmenĘení bloku programu

         mov       bx,ss                    ; segment zásobníku
         add       bx,(2*200h + 100h)/ 16   ; pęiçtení velikosti zásobníku
         mov       ax,es
         sub       bx,ax                    ; velikost programu
         mov       ah,4ah
         int       21h                      ; zmenĘení alokaçního bloku

; ------ naçtení souboru obrázkľ PCX

         call      ReadPCX                  ; naçtení souboru obrázkľ PCX
         mov       dx,offset PCXTxt         ; text - chyba PCX
         jc        Start11                  ; chyba PCX

; ------ naçtení souboru scén SCN

         call      ReadSCN                  ; naçtení souboru scén SCN
         mov       dx,offset SCNTxt         ; text - chyba SCN
         jc        Start11                  ; chyba SCN

; ------ inicializace videokarty

         call      InitVMod                 ; inicializace videomódu
         jnc       Start1                   ; inicializace je OK

; ------ chyba - nepovolená videokarta

Start10: mov       dx,offset CardTxt        ; text - není karta EGA/VGA
Start11: mov       ah,9
         int       21h                      ; zobrazení textu DOS
         mov       ax,4c01h
         int       21h

; ------ inicializace hodin

Start1:  call      CekInit                  ; inicializace hodin

; ------ inicializace adres obrázkľ

         call      InitObr                  ; inicializace adres obrázkľ

; ------ obsluha demonstrace

Start2:  call      Demo                     ; obsluha demonstrace

; ------ zruĘení znaku klávesy

         mov       ah,0
         int       16h

; ------ ESC nebo Ctrl-Break - pęeruĘení hry

         or        ax,ax
         jz        Start3
         cmp       al,27
         jne       Start4

; ------ ukonçení hry

Start3:  call      SoundOff                 ; vypnutí zvuku
         mov       ah,0
         mov       al,ds:[OldVMod]          ; pľvodní videomód
         call      Int10                    ; návrat videomódu

         push      ds
         mov       dx,ds:[UvTxt]            ; adresa úvodního textu
         mov       ax,SEG ScenSegm
         mov       ds,ax
         mov       ah,9
         int       21h                      ; zobrazení úvodního textu
         pop       ds

         mov       ax,4c00h
         int       21h                      ; konec programu

; ------ start scény

Start4:  mov       al,ds:[AktScen]
         call      InitScen                 ; inicializace scény AL (0=DEMO)
         call      DispScen
         call      DispInf                  ; zobrazení informaçního ęádku
Start41: call      FlushKey                 ; vyprázdłní bufferu klávesnice
         mov       word ptr ds:[Autom],0    ; není automat

; ------ çekání na ças pro jeden krok

Start5:  call      TestTime                 ; inicializace çítaçe çasu
         jc        Start5                   ; není krok

; ------ test stisku klávesy

         mov       ah,1
         int       16h                      ; je stisk klávesy ?
         jz        Start535                 ; není stisk klávesy

; ------ F4 zadání hesla

         cmp       ax,3e00h                 ; F4
         jne       Start530
         mov       ah,0
         int       16h
         jmp       Heslo

; ------ ESC nebo Ctrl-Break - pęeruĘení hry

Start530:or        ax,ax
         jz        Start531
         cmp       al,27
         jne       Start532
Start531:mov       ah,0
         int       16h
         jmp       Start61

; ------ F1 - automatickś reĹim

Start532:cmp       ax,3b00h                 ; F1
         jne       Start534                 ; není F1
         cmp       word ptr ds:[Smer],0     ; pohybuje se jiĹ vlak ?
         jne       Start534                 ; pohybuje se jiĹ
         cmp       word ptr ds:[Autom],0    ; je jiĹ automatickś reĹim ?
         jne       Start534                 ; je jiĹ automatickś reĹim
         mov       ah,0
         int       16h                      ; zruĘení znaku z klávesnice
         call      InitAuto                 ; inicializace automatického reĹimu

; ------ F2 - zvuk

Start534:cmp       ax,3c00h                 ; F2
         jne       Start535
         mov       ah,0
         int       16h
         xor       byte ptr ds:[Zvuk],1

; ------ zvśĘení fáze objektľ

Start535:call      IncFaze                  ; zvśĘení fáze
         call      OpenVrat                 ; otevęení vrat

; ------ smłr lze zmłnit pouze pęi fázi 0

         cmp       byte ptr ds:[Faze],0     ; je fáze 0 ?
         jne       Start5                   ; ne - dalĘí krok

; ------ zmłna smłru automatem

         call      GetAuto                  ; smłr z automatického reĹimu
         jnc       Start652                 ; je automat - posun

; ------ naçtení dalĘí klávesy

STart60: mov       ah,1
         int       16h
         jz        Start69                  ; není klávesa
Start603:mov       ah,0
         int       16h                      ; naçtení klávesy

; ------ F2 - zvuk

         cmp       ax,3c00h                 ; F2
         jne       Start604
         xor       byte ptr ds:[Zvuk],1
         jmp       short Start60

; ------ F4 - zadání hesla

Start604:cmp       ax,3e00h                 ; F4
         jne       Start606
         jmp       Heslo                    ; zadání hesla

; ------ pęeruĘení scény ESC nebo Ctrl-Break

Start606:or        ax,ax
         jz        Start61
         cmp       al,27
         jne       Start62
Start61: call      SoundOff
         jmp       Start2

; ------ zmłna smłru pęi stisku klávesy

Start62: cmp       ah,48h
         jne       Start63
         mov       dx,0ff00h                ; nahoru
         jmp       short Start652

Start63: cmp       ah,4bh
         jne       Start64
         mov       dx,0ffh                  ; vlevo
         jmp       short Start652

Start64: cmp       ah,4dh
         jne       Start65
         mov       dx,1                     ; vpravo
         jmp       short Start652

Start65: cmp       ah,50h
         jne       Start60
         mov       dx,1*256                 ; dolľ

; ------ nastavení nového smłru podle DX

Start652:cmp       dx,word ptr ds:[Smer]
         je        Start60                  ; smłr je jiĹ nastaven
         mov       ds:[Smer],dx             ; novś smłr

; ------ test, zda bude posun vlaku

Start69: mov       dx,ds:[Smer]
         or        dx,dx
         jz        Start6

; ------ test sráĹky na nové pozici pęi posunu o DX

         call      TestSraz                 ; test sráĹky vlaku
         jnc       Start6a                  ; není sráĹka
         jmp       Start8                   ; havárie

; ------ posun vlaku smłrem DX

Start6a: call      PosVlak                  ; posun vlaku ve smłru DX

; ------ test, zda je vlak jiĹ ve vratech (tj. konec scény)

         mov       dx,word ptr ds:[MapVlak+1]
         cmp       dx,ds:[PozVrat]
         je        Start7                   ; konec hry
Start6:  jmp       Start5

; ------ úspłĘné ukonçení scény

Start7:  mov       word ptr ds:[CitSound],0 ; vypnutí vĘech zvukľ

         mov       bx,2200
         mov       ax,800
         mov       dx,250
         mov       cx,2
Start711:call      SetSound
         xchg      ax,bx
         call      Cekej
         call      SetSound
         xchg      ax,bx
         call      Cekej
         sub       bx,8
         dec       dx
         jnz       Start711
         call      SoundOff

         call      ClosScen                 ; uzavęení scény

         cmp       word ptr ds:[Autom],0    ; byl to automat ?
         jne       Start713                 ; byl to automat

         inc       byte ptr ds:[AktScen]    ; zvśĘení çísla scény

Start713:call      ClearInf                 ; vymazání informaçního ęádku

         mov       ax,ds:[NumScen]          ; poçet scén
         cmp       ds:[AktScen],al          ; je to poslední scéna ?
         jbe       Start72                  ; není poslední scéna
         mov       byte ptr ds:[AktScen],1  ; posun na 1. scénu
         jmp       Absol                    ; absolutní vítłz hry

Start72: call      DispAScn                 ; zobrazení informací aktuální scény

         call      FlushKey                 ; vyprázdłní bufferu klávesnice

         mov       ah,0
         int       16h                      ; çekání na stisk libovolné klávesy

         mov       al,ds:[AktScen]          ; aktuální scéna
         call      InitScen                 ; inicializace scény AL

         call      OpenScen                 ; otevęení scény

         call      DispInf                  ; zobrazení informaçního ęádku

         jmp       Start41                  ; novś start hry

; ------ havárie

Start8:  mov       byte ptr ds:[MapVlak],0  ; pęíznak sráĹky

         call      DispKec                  ; zobrazení hláĘení pęi sráĹce

         mov       word ptr ds:[CitVyb],120  ; çítaç vśbuchu

         mov       al,SR1                   ; sráĹka
Start80: mov       dx,word ptr ds:[MapVlak+1]
         call      DispObr

Start81:
         cmp       word ptr ds:[CitVyb],0
         je        Start86
         dec       word ptr ds:[CitVyb]
         jnz       Start85
         call      SoundOff
         jmp       short Start86

Start85: push      ax
         mov       bx,ds:[CitVyb]
         mov       ax,420
         sub       ax,ds:[CitVyb]
         shl       ax,1
         shl       ax,1
         shl       ax,1
         shl       ax,1
         mov       bx,word ptr cs:[bx+cs:Start]
         and       bx,0fffh
         add       ax,bx
         call      SetSound
         pop       ax

Start86:
         mov       cx,9
         call      Cekej

         call      TestTime
         jc        Start81

         call      IncFaze

         inc       ax
         cmp       al,SRA+1
         jb        Start80

         mov       al,SR8

         push      ax
         mov       ah,1
         int       16h
         pop       ax
         jz        Start80

         call      SoundOff

Start82: call      FlushKey
Start83: jmp       Start4

; -----------------------------------------------------------------------------
;        demonstrace (ukonçení stiskem kterékoliv klávesy)
; -----------------------------------------------------------------------------
;■
Demo     PROC      NEAR

; ------ úschova aktivní scény

         mov       al,ds:[AktScen]          ; aktivní scéna
         push      ax                       ; úschova aktivní scény

; ------ çíslo dalĘí scény

Demo1:   cmp       byte ptr ds:[AktScen],0  ; byla DEMO scéna ?
         mov       al,0                     ; bude DEMO scéna
         jne       Demo16                   ; nebyla DEMO scéna
Demo12:  mov       si,ds:[RndUkaz]          ; ukazatel náhody
         mov       al,cs:[si]               ; náhodnś bajt
         push      ds
         xor       bx,bx
         mov       ds,bx
         xor       al,ds:[46ch]
         pop       ds
         inc       si
         cmp       si,1000h
         jb        Demo14
         xor       si,si
Demo14:  mov       ds:[RndUkaz],si
         or        al,al
         jz        Demo12
         cmp       al,byte ptr ds:[NumScen]
         ja        Demo12
Demo16:  mov       ds:[AktScen],al

; ------ inicializace a zobrazení scény AL

         call      InitScn0                 ; inicializace scény AL (0=DEMO)
         call      ClearInf                 ; vymazání informaçního ęádku
         cmp       byte ptr ds:[AktScen],0  ; je DEMO scéna ?
         je        Demo18                   ; je DEMO scéna
         call      DispInf                  ; zobrazení informaçního ęádku
Demo18:  call      DispScen                 ; zobrazení scény
         mov       byte ptr ds:[CitTit],0   ; çítaç titulku
         mov       word ptr ds:[AutomCek],0 ; çítaç çekání po DEMO
         mov       word ptr ds:[Autom],0    ; není automat
         call      InitAuto                 ; inicializace automatického reĹimu

; ------ test stisku klávesy

Demo2:   mov       ah,1
         int       16h                      ; je stisk klávesy ?
         jnz       Demo8                    ; je stisk klávesy

; ------ test, zda bude krok

         call      TestTime                 ; test çasu
         jc        Demo2                    ; çekání na ças pro jeden krok

; ------ zvśĘení fáze objektľ

         call      IncFaze                  ; zvśĘení fáze
         call      OpenVrat                 ; otevęení vrat

; ------ posun bude pouze pęi fázi 0

         cmp       byte ptr ds:[Faze],0     ; bude posun ?
         jne       Demo2                    ; nebude posun

; ------ naçtení posunu vlaku

         call      GetAuto                  ; dalĘí posun vlaku pro DEMO
         jnc       Demo3                    ; je dalĘí krok
         inc       word ptr ds:[AutomCek]   ; çítaç çekání
         cmp       word ptr ds:[AutomCek],1*(18/2/3) ; çekání po DEMO
         jb        Demo2                    ; dalĘí çekání
         jmp       Demo1                    ; dalĘí scéna

; ------ posun vlaku

Demo3:   mov       ds:[Smer],dx             ; novś smłr vlaku
         or        dx,dx                    ; bude posun vlaku ?
         jz        Demo2                    ; nebude posun vlaku
         call      TestSraz                 ; test sráĹky vlaku
         jnc       Demo4                    ; není sráĹka
Demo32:  xor       ax,ax
         mov       ds:[Smer],ax             ; zastavení vlaku
         mov       ds:[Autom],ax            ; zastavení automatu
         jmp       short Demo2
Demo4:   call      PosVlak                  ; posun vlaku

; ------ posun titulku

         cmp       byte ptr ds:[AktScen],0  ; je DEMO scéna ?
         jne       Demo5                    ; není DEMO scéna
         mov       al,ds:[MapVlak+1]        ; pozice vlaku
         shl       al,1                     ; pozice vlaku * 2
         sub       al,2                     ; bez poçátku
         jbe       Demo5                    ; nepovolená pozice
         cmp       al,34
         ja        Demo5                    ; nepovolená pozice
         cmp       byte ptr ds:[CitTit],34  ; je jiĹ titulek maximální ?
         jae       Demo5                    ; titulek je jiĹ maximální
         mov       ds:[CitTit],al           ; nová délka titulku
         call      DispTit                  ; zobrazení titulku

; ------ test, zda je vlak jiĹ ve vratech

Demo5:   mov       ax,word ptr ds:[MapVlak+1] ; pozice vlaku
         cmp       ax,ds:[PozVrat]          ; je jiĹ ve vratech ?
         jne       Demo2                    ; není jeĘtł ve vratech
         jmp       short Demo32

; ------ F2 - zvuk

Demo8:   cmp       ax,3c00h                 ; F2
         jne       Demo9
         mov       ah,0
         int       16h
         xor       byte ptr ds:[Zvuk],1
         jmp       Demo2

; ------ návrat pľvodní aktivní scény

Demo9:   pop       ax
         mov       ds:[AktScen],al          ; návrat pľvodní aktivní scény
         ret

Demo     ENDP

; -----------------------------------------------------------------------------
;        inicializace automatického reĹimu (NZ=není)
; -----------------------------------------------------------------------------

InitAuto PROC      NEAR

         push      ds
         mov       ah,0
         mov       al,ds:[AktScen]          ; aktivní scéna
         shl       ax,1                     ; AX = offset adresy
         xchg      ax,si                    ; SI <- offset adresy
         mov       si,ds:[si+AdrScen]       ; adresa scény
         mov       ax,SEG ScenSegm          ; AX <- segment scén
         mov       ds,ax                    ; DS <- segment scén
         cld
InitAut2:lodsb                              ; naçtení znaku
         cmp       al," "                   ; je platnś znak ?
         jbe       InitAut2                 ; vypuĘtłní neplatnśch znakľ
         cmp       al,"!"                   ; je DEMO ?
         pop       ds
         jne       InitAut4                 ; není DEMO
         mov       ds:[Autom],si            ; ukazatel pro DEMO
InitAut4:ret

InitAuto ENDP

; -----------------------------------------------------------------------------
;        poskytnutí smłru pro automatickś pohyb -> DX (CY=není, DX=0 konec)
; -----------------------------------------------------------------------------

GetAuto  PROC      NEAR

; ------ test, zda je automat zapnut

         cmp       word ptr ds:[Autom],1    ; je automat ?
         jb        GetAuto9                 ; není automat

; ------ naçtení dalĘího znaku automatu

GetAuto2:mov       si,ds:[Autom]            ; ukazatel automatického reĹimu
GetAuto3:push      ds
         mov       ax,SEG ScenSegm
         mov       ds,ax                    ; segment definice scén
         cld
         lodsb                              ; naçtení znaku
         pop       ds
         mov       ds:[Autom],si            ; novś ukazatel pro automatickś reĹim

; ------ vypuĘtłní komentáęe

         cmp       al,";"
         jne       GetAuto5

         push      ds
         mov       ax,SEG ScenSegm
         mov       ds,ax                    ; segment definice scén
         cld
GetAuto4:lodsb
         cmp       al," "
         jae       GetAuto4
         pop       ds
         jmp       short GetAuto3

; ------ konverze na velké písmeno

GetAuto5:cmp       al,"a"
         jb        GetAuto6
         cmp       al,"z"
         ja        GetAuto6
         sub       al,32

; ------ nahoru

GetAuto6:mov       dx,0ff00h                ; nahoru
         cmp       al,"U"
         je        GetAuto8                 ; nahoru

; ------ vlevo

         mov       dx,00ffh                 ; vlevo
         cmp       al,"L"
         je        GetAuto8                 ; vlevo

; ------ vpravo

         mov       dx,0001h                 ; vpravo
         cmp       al,"R"
         je        GetAuto8                 ; vpravo

; ------ dolľ

         mov       dx,0100h                 ; dolľ
         cmp       al,"D"
         je        GetAuto8                 ; dolľ

; ------ zastavení

         cmp       al,"S"
         je        GetAuto7
         cmp       al,"."
         je        GetAuto7
         cmp       al,"#"                   ; je jiĹ definice scény ?
         jne       GetAuto2
GetAuto7:xor       dx,dx                    ; DX <- 0 zastavení
         mov       ds:[Autom],dx            ; ukonçení automatického reĹimu

GetAuto8:clc
GetAuto9:ret

GetAuto  ENDP

; -----------------------------------------------------------------------------
;        test sráĹky vlaku pęi posunu ve smłru DX (CY=bude sráĹka)
; -----------------------------------------------------------------------------

TestSraz PROC      NEAR

; ------ prvek na nové pozici

         push      dx
         add       dl,ds:[MapVlak+1]
         add       dh,ds:[MapVlak+2]
         mov       al,20                    ; poçet pozic
         mul       dh                       ; pęepoçet ęádku na offset
         add       al,dl
         adc       ah,0
         add       ax,offset Pole
         xchg      ax,si                    ; SI <- adresa v poli
         mov       al,ds:[si]               ; prvek na nové pozici
         pop       dx

; ------ test, zda bude sráĹka

         cmp       al,0                     ; mezera ?
         je        TestSra6                 ; je prázdné políçko
         cmp       al,VECI                  ; posbírá vłc ?
         jae       TestSra4                 ; posbírá vłc
         cmp       al,VRA+1                 ; budou otevęená vrata ?
         jb        TestSra2                 ; jsou zavęená vrata nebo vlak
         cmp       al,VRA+6                 ; otevęená vrata ?
         jb        TestSra6                 ; jsou otevęená vrata
TestSra2:stc                                ; havárie
         ret

; ------ bude posbírání vłci

TestSra4:mov       word ptr ds:[AdrSound],offset TabSVec
         mov       word ptr ds:[CitSound],offset(TabSVec0-TabSVec) + 1
         jmp       short TestSra8

; ------ bude jen posun lokomotivy

TestSra6:mov       word ptr ds:[AdrSound],offset TabSLok
         mov       word ptr ds:[CitSound],offset(TabSLok0-TabSLok) + 1
TestSra8:clc
         ret

TestSraz ENDP

; -----------------------------------------------------------------------------
;        zobrazení informací aktuální scény (pęed otevęením scény)
; -----------------------------------------------------------------------------

DispAScn PROC      NEAR

         mov       di,(24/2-1)*8*40 + (40-10)/2
         mov       si,offset ScenTxt
         mov       ah,10
         call      DispTxt

         mov       al,ds:[AktScen]
         mov       ah,0
         mov       ch,14
         call      DispNum

         mov       al," "
         call      DispChr

         mov       di,(24/2+1)*8*40 + (40-13)/2
         mov       ah,10
         mov       si,offset Hes2Txt
         call      DispTxt

         mov       al,5
         mul       byte ptr ds:[AktScen]
         add       ax,offset TabHesel
         xchg      ax,si
         mov       ah,14
         mov       cx,5
DispASc2:cld
         lodsb
         call      DispChr
         loop      DispASc2

         mov       al," "
         call      DispChr
         ret

DispAScn ENDP

; *****************************************************************************
;
;                          Obsluha souborľ
;
; *****************************************************************************

; -----------------------------------------------------------------------------
;        sestavení jména k domovskému souboru (pęípona DS:BX) -> DS:DX
; -----------------------------------------------------------------------------

HomeFile PROC      NEAR

; ------ nalezení jména souboru

         push      ds
         push      ds
         pop       es                       ; ES <- datovś segment
         mov       ds,ds:[SegmPSP]          ; DS <- segment PSP
         mov       ds,ds:[2ch]              ; segment prostęedí
;         mov       es:[BlokPlay],ds         ; adresa prostęedí
         xor       si,si
HomeFil1:inc       si
         cmp       word ptr ds:[si-1],0
         jne       HomeFil1
         inc       si                       ; pęeskoçení koncové 0
         inc       si
         inc       si                       ; pęeskoçení poçtu ęetłzcľ

; ------ pęenesení jména souboru

         cld
         mov       di,offset FileName       ; buffer jména souboru
         mov       dx,di                    ; DX <- jméno souboru
         xor       cx,cx                    ; CX <- 0 není pęípona
HomeFil2:lodsb                              ; naçtení znaku
         cmp       al,"."
         jne       HomeFil3
         mov       cx,di                    ; adresa pęípony
HomeFil3:cmp       di,offset FileName+120
         jae       HomeFil4
         stosb
         cmp       al,0
         jne       HomeFil2
         dec       di

; ------ pęidání pęípony

HomeFil4:jcxz      HomeFil5                 ; nenalezena pęípona
         mov       di,cx                    ; DI <- nalezená pęípona
HomeFil5:mov       al,"."
         stosb
         pop       ds
         mov       si,bx
         movsw
         movsw
         ret

HomeFile ENDP

; -----------------------------------------------------------------------------
;        naçtení souboru obrázkľ PCX (CY=chyba)
; -----------------------------------------------------------------------------

ReadPCX  PROC      NEAR

; ------ otevęení souboru PCX

         mov       bx,offset FilePCX        ; jméno souboru PCX
         call      HomeFile                 ; sestavení jména souboru
         mov       ax,3d00h
         int       21h                      ; otevęení souboru
         jc        ReadPCX9                 ; chyba otevęení souboru
         xchg      ax,bx                    ; BX <- identifikátor souboru

; ------ pęíprava k naçtení souboru

         mov       ax,SEG ObrSegm           ; segment obrázkľ
         mov       es,ax                    ; ES <- segment obrázkľ
         mov       ax,100h                  ; AH <- 1 není dalĘí bajt
         cld
         xor       di,di                    ; ukládací adresa do bufferu

; ------ naçtení bufferu

         call      ReadBuff                 ; naçtení bufferu
         jc        ReadPCX8                 ; chyba
         add       si,128                   ; pęeskoçení záhlaví
         sub       cx,128                   ; odeçtení záhlaví
         jb        ReadPCX8                 ; chyba

; ------ ovłęení záhlaví PCX

         cmp       byte ptr ds:[Buffer],10
         stc
         jne       ReadPCX8

; ------ naçtení souboru

         mov       dx,40*200*4              ; poçet bajtľ k naçtení
ReadPCX2:call      ReadByte                 ; naçtení dalĘího bajtu
         jc        ReadPCX8                 ; chyba
         stosb                              ; uloĹení bajtu
         dec       dx                       ; çítaç bajtľ
         jnz       ReadPCX2                 ; dalĘí bajt

; ------ uzavęení souboru

ReadPCX8:pushf
         mov       ah,3eh
         int       21h                      ; uzavęení souboru
         popf
ReadPCX9:ret

ReadPCX  ENDP

; -----------------------------------------------------------------------------
;        naçtení jednoho bajtu ze vstupního bufferu (je CLD !)
; -----------------------------------------------------------------------------
; VSTUP: AL=stará hodnota bajtu
;        AH=çítaç opakování bajtu (1=bude dalĘí bajt)
;        DS:SI=adresa bufferu
;        CX=poçet zbylśch bajtľ
;        CLD=smłr nahoru
; VŁSTUP: CY=chyba
; -----------------------------------------------------------------------------

ReadByte PROC      NEAR

; ------ dalĘí opakování bajtu AL

         dec       ah                       ; çítaç opakování bajtu
         jnz       ReadByt6                 ; je dalĘí opakování bajtu

; ------ naçtení dalĘího bajtu z bufferu

ReadByt0:jcxz      ReadByt8                 ; je jiĹ konec bufferu
ReadByt1:lodsb                              ; naçtení dalĘího bajtu
         dec       cx                       ; sníĹení çítaçe bajtľ

; ------ test, zda je opakování bajtu

         mov       ah,1                     ; bajt se nebude opakovat
         cmp       al,0c0h                  ; je platnś datovś bajt ?
         jb        ReadByt6                 ; je platnś datovś bajt

; ------ úschova poçtu opakování bajtu

         and       al,3fh                   ; poçet opakování bajtu
         mov       ah,al                    ; poçet opakování bajtu

; ------ naçtení bajtu k opakování

         jcxz      ReadByt9                 ; je jiĹ konec bufferu
ReadByt2:lodsb                              ; naçtení bajtu k opakování
         dec       cx                       ; sníĹení çítaçe bajtľ
         or        ah,ah                    ; je nłjakś bajt ?
         jz        ReadByt0                 ; není bajt
ReadByt6:clc                                ; pęíznak operace OK
ReadByt7:ret

; ------ naçtení dalĘích dat ze souboru do bufferu - çást 1

ReadByt8:call      ReadBuff                 ; naçtení dalĘí çásti souboru
         jc        ReadByt7                 ; chyba
         stc
         jcxz      ReadByt7                 ; chyba
         jmp       short ReadByt1

; ------ naçtení dalĘích dat ze souboru do bufferu - çást 2

ReadByt9:call      ReadBuff                 ; naçtení dalĘí çásti souboru
         jc        ReadByt7
         stc
         jcxz      ReadByt7                 ; chyba
         jmp       short ReadByt2

ReadByte ENDP

; -----------------------------------------------------------------------------
;        naçtení obsahu bufferu ze souboru BX -> SI=adresa, CX=bajtľ, CY chyba
; -----------------------------------------------------------------------------

ReadBuff PROC      NEAR

         push      ax
         push      dx

         mov       dx,offset Buffer         ; vstupní buffer souboru
         mov       si,dx                    ; ukazatel na zaçátek bufferu
         mov       ah,3fh
         mov       cx,BuffSize              ; velikost bufferu
         int       21h                      ; naçtení bufferu
         xchg      ax,cx                    ; CX <- poçet bajtľ
         cld

         pop       dx
         pop       ax
         ret

ReadBuff ENDP

; -----------------------------------------------------------------------------
;        naçtení souboru scén SCN
; -----------------------------------------------------------------------------
;■
ReadSCN  PROC      NEAR

; ------ otevęení souboru SCN

         mov       bx,offset FileSCN        ; jméno souboru SCN
         call      HomeFile                 ; sestavení jména souboru
         mov       ax,3d00h
         int       21h                      ; otevęení souboru
         jnc       ReadScn1
         jmp       ReadSCN9                 ; chyba otevęení souboru

ReadScn1:xchg      ax,bx                    ; BX <- identifikátor souboru

; ------ naçtení souboru definice scén

         push      ds
         mov       ax,SEG ScenSegm          ; segment definice scén
         mov       ds,ax                    ; DS <- segment definice scén
         mov       ah,3fh
         xor       dx,dx
         mov       cx,-1                    ; max. velikost souboru
         int       21h                      ; naçtení souboru
         pop       ds
         jnc       ReadSc12
         jmp       ReadSCN8                 ; chyba
ReadSc12:xchg      ax,cx                    ; CX <- poçet naçtenśch bajtľ

; ------ nalezení úvodního textu

         cld
         xor       si,si
         call      ReadScnL                 ; nalezení prvního platného ęádku
         jc        ReadScn7                 ; není dalĘí ęádek
         mov       ds:[UvTxt],si            ; adresa úvodního textu
ReadSc14:call      ReadScnC                 ; naçtení znaku
         jc        ReadScn7
         cmp       al,"$"
         jne       ReadSc14

; ------ inicializace adres scén

         mov       di,offset AdrScen        ; adresy scén
         mov       bx,offset TabHesel       ; tabulka hesel
ReadScn2:call      ReadScnL                 ; nalezení prvního ęádku
         jc        ReadScn7                 ; není dalĘí ęádek

         mov       dl,5                     ; délka hesla
ReadSc21:call      ReadScnC                 ; naçtení znaku
         jc        ReadScn7                 ; není dalĘí znak
         cmp       al," "
         ja        ReadSc22
         dec       si
         mov       al," "
ReadSc22:cmp       al,"a"
         jb        ReadSc23
         cmp       al,"z"
         ja        ReadSc23
         sub       al,32
ReadSc23:mov       ds:[bx],al
         inc       bx
         dec       dl
         jnz       ReadSc21

ReadSc24:mov       ds:[di],si               ; adresa scény
         inc       di
         inc       di

         mov       dl,12                    ; poçet poĹadovanśch ęádkľ

ReadScn3:call      ReadScnL                 ; nalezení zaçátku ęádku
         jc        ReadScn7                 ; není dalĘí ęádek

ReadSc32:call      ReadScnC
         cmp       al," "
         jbe       ReadSc32
         cmp       al,"!"
         jne       ReadSc36
ReadSc34:call      ReadScnC
         jc        ReadScn7
         cmp       al," "
         jae       ReadSc34
         jmp       short ReadScn3

ReadSc36:dec       si
         inc       cx
         mov       dh,20                    ; poçet poĹadovanśch pozic
ReadScn4:call      ReadScnC                 ; naçtení dalĘího znaku
         jc        ReadScn7                 ; není dalĘí znak
         cmp       al," "
         jbe       ReadScn4
         dec       dh                       ; çítaç platnśch znakľ
         jnz       ReadScn4                 ; dalĘí znak

         dec       dl                       ; çítaç ęádkľ
         jnz       ReadScn3                 ; dalĘí ęádek

         inc       word ptr ds:[NumScen]    ; scéna je platná
         jmp       short ReadScn2           ; dalĘí scéna

; ------ uzavęení souboru

ReadScn7:cmp       byte ptr ds:[NumScen],3  ; minimálnł 1 DEMO + 1 scéna
         dec       word ptr ds:[NumScen]    ; bez DEMO scény
ReadSCN8:pushf
         mov       ah,3eh
         int       21h                      ; uzavęení souboru
         popf
ReadSCN9:ret

ReadSCN  ENDP

; -----------------------------------------------------------------------------
;        nalezení zaçátku platného ęádku definice scény -> CY=není
; -----------------------------------------------------------------------------

ReadScnL:call      ReadScnC                 ; naçtení znaku
         jc        ReadScL4                 ; není dalĘí znak
         cmp       al," "
         jbe       ReadScnL
         cmp       al,";"
         jne       ReadScL2

ReadScL1:call      ReadScnC                 ; naçtení znaku
         jc        ReadScL4                 ; není dalĘí znak
         cmp       al,10
         jne       ReadScL1                 ; nalezení znaku LF
         jmp       short ReadScnL

ReadScL2:dec       si                       ; návrat znaku
         inc       cx                       ; návrat çítaçe znakľ
         clc                                ; pęíznak platnosti znaku
ReadScL4:ret

; -----------------------------------------------------------------------------
;        naçtení znaku z definice scén -> CY chyba
; -----------------------------------------------------------------------------

ReadScnC:stc
         jcxz      ReadScC2

         push      ds

         push      ax
         mov       ax,SEG ScenSegm          ; segment scén
         mov       ds,ax
         pop       ax

         lodsb
         dec       cx
         pop       ds
         clc

ReadScC2:ret

; -----------------------------------------------------------------------------
;        celkové ukonçení hry - absolutní vítłz
; -----------------------------------------------------------------------------
;■
Absol    PROC      NEAR

         mov       di,9*8*40+5
         mov       si,offset Bla1Txt
         mov       ah,14
         call      DispTxt
         mov       di,10*8*40+5
         call      DispTxt
         mov       di,11*8*40+5
         push      si
         mov       si,offset Bla1Txt
         call      DispTxt
         pop       si
         mov       ah,10
         mov       di,12*8*40+5
         call      DispTxt
         mov       di,13*8*40+5
         call      DispTxt
         mov       si,offset Bla1Txt
         mov       di,14*8*40+5
         call      DispTxt

         call      FlushKey
         mov       ah,0
         int       16h
         jmp       Start2                   ; návrat k demonstraci

Absol    ENDP

; -----------------------------------------------------------------------------
;        zadání hesla
; -----------------------------------------------------------------------------
;■
Heslo    PROC      NEAR

         push      ds
         pop       es

; ------ naçtení aktivního hesla

         mov       al,5
         mul       byte ptr ds:[AktScen]
         add       ax,offset TabHesel
         xchg      ax,si
         mov       cx,5
         mov       di,offset BuffHes
         cld
         rep       movsb

; ------ zobrazení hesla

         mov       bx,offset BuffHes        ; ukazatel v bufferu hesla

Heslo2:
         mov       di,24*8*40 + 14
         mov       ah,12
         mov       si,offset Hes2Txt
         call      DispTxt

         mov       si,offset BuffHes
         mov       cx,5
Heslo23: mov       ah,14
         cmp       si,bx
         jne       Heslo232

;         mov       ah,9
;         mov       al,"█"
;         call      DispChr
;         dec       di

         mov       ah,14 + 80h
;         mov       ah,14 XOR 9 + 80h

Heslo232:cld
         lodsb
         call      DispChr
         loop      Heslo23

; ------ çekání na zadání klávesy

Heslo24: call      TestTime                 ; inicializace çítaçe çasu
         jc        Heslo25                  ; není krok
         call      IncFaze                  ; zvśĘení fáze
         call      OpenVrat                 ; otevęení vrat

Heslo25: mov       ah,1
         int       16h
         jz        Heslo24
         mov       ah,0
         int       16h

         cmp       al,13
         je        Heslo5

; ------ pęeruĘení zadání ESC (nebo neplatné heslo)

         or        ax,ax
         jz        Heslo27
         cmp       al,27
         jne       Heslo3

Heslo27:
         call      DispInf
         jmp       Start60                  ; pęeruĘení bez dalĘí funkce

; ------ kurzor vpravo

Heslo3:  cmp       ax,4d00h
         je        Heslo42

; ------ kurzor vlevo

         cmp       al,8
         je        Heslo31
         cmp       al,7fh
         je        Heslo31
         cmp       ax,5300h
         je        Heslo31
         cmp       ax,4b00h
         jne       Heslo32
Heslo31: cmp       bx,offset BuffHes
         jbe       Heslo43
         dec       bx
         jmp       short Heslo43

; ------ vloĹení znaku

Heslo32: cmp       al,"a"
         jb        Heslo33
         cmp       al,"z"
         ja        Heslo33
         sub       al,32
Heslo33: cmp       al," "
         jb        Heslo24
;         je        Heslo34
;         cmp       al,"0"
;         jb        Heslo24
;         cmp       al,"9"
;         jbe       Heslo34
;         cmp       al,"A"
;         jb        Heslo24
;         cmp       al,"Z"
;         ja        Heslo24
Heslo34: mov       ds:[bx],al

Heslo42: cmp       bx,offset BuffHes+4
         jae       Heslo43
         inc       bx
Heslo43: jmp       Heslo2

; ------ ukonçení zadání hesla ENTER

Heslo5:  mov       si,offset TabHesel+5
         mov       dx,1                     ; ukazatel çísla scény
         cld
Heslo52: mov       di,offset BuffHes
         mov       cx,5
         push      si
         repe      cmpsb
         pop       si
         je        Heslo55
         add       si,5
         inc       dx
         cmp       dx,ds:[NumScen]
         jbe       Heslo52
         jmp       short Heslo27

Heslo55: mov       ds:[AktScen],dl
         jmp       Start4

Heslo    ENDP

; -----------------------------------------------------------------------------
;        uzavęení scény
; -----------------------------------------------------------------------------

ClosScen PROC      NEAR

         mov       dh,0
         mov       al,ZED
ClosScn1:mov       cx,20
         mov       dl,0
ClosScn2:call      DispObr
         inc       dx
         loop      ClosScn2
         mov       cx,60
         call      Cekej
         inc       dh
         cmp       dh,12
         jne       ClosScn1
         ret

ClosScen ENDP

; -----------------------------------------------------------------------------
;        otevęení scény
; -----------------------------------------------------------------------------

OpenScen PROC      NEAR

         mov       si,offset Pole+12*20-20
         mov       dh,11
OpenScn1:mov       cx,20
         mov       dl,0
OpenScn2:cld
         lodsb
         call      DispObr
         inc       dx
         loop      OpenScn2
         sub       si,2*20
         mov       cx,60
         call      Cekej
         dec       dh
         jns       OpenScn1
         ret

OpenScen ENDP

; -----------------------------------------------------------------------------
;        zobrazení scény
; -----------------------------------------------------------------------------

DispScen PROC      NEAR

         mov       si,offset Pole
         mov       dh,0
DispScn1:mov       cx,20
         mov       dl,0
DispScn2:cld
         lodsb
         cmp       al,LO1
         jne       DispScn3
         mov       al,LO3
DispScn3:call      DispObr
         inc       dx
         loop      DispScn2
         inc       dh
         cmp       dh,12
         jne       DispScn1
         ret

DispScen ENDP

; -----------------------------------------------------------------------------
;        vymazání informaçního ęádku
; -----------------------------------------------------------------------------

ClearInf PROC      NEAR

         mov       di,24*8*40
         mov       ax,15*256+" "            ; znak a barva k vymazání
         mov       cx,40                    ;
ClearIn1:call      DispChr
         loop      ClearIn1
         ret

ClearInf ENDP

; -----------------------------------------------------------------------------
;        zobrazení informaçního ęádku
; -----------------------------------------------------------------------------

DispInf  PROC      NEAR

         call      ClearInf                 ; vymazání informaçního ęádku

; ------ úvodní text

DispInf1:mov       di,24*8*40
         mov       ah,10
         mov       si,offset SkorTxt
         call      DispTxt

         mov       di,24*8*40 + 40-6-3
         call      DispTxt

         mov       di,24*8*40 + 16
         mov       ah,12
         call      DispTxt

         mov       ch,14
         mov       al,ds:[AktScen]
         mov       ah,0
         mov       di,24*8*40 + 40-2
         call      DispNum

         call      DispSkor                 ; zobrazení skóre
         ret

DispInf  ENDP

; -----------------------------------------------------------------------------
;        zobrazení skóre
; -----------------------------------------------------------------------------

DispSkor PROC      NEAR

         push      ax
         push      cx
         push      dx
         push      di

         cmp       byte ptr ds:[AktScen],0  ; je DEMO scéna ?
         je        DispSko6                 ; je DEMO scéna

         mov       di,24*8*40 + 6
         mov       ch,14
         mov       ax,ds:[Skore]
         or        ax,ax
         jz        DispSko4
DispSko3:call      DispNum
DispSko4:mov       al,"0"
         mov       ah,14
         call      DispChr

DispSko6:pop       di
         pop       dx
         pop       cx
         pop       ax
         ret

DispSkor ENDP

; -----------------------------------------------------------------------------
;        otevęení vrat
; -----------------------------------------------------------------------------

OpenVrat PROC      NEAR

         push      ax
         push      cx
         push      dx
         push      si

         cmp       word ptr ds:[CitVeci],0
         jne       OpenVr8

         mov       dx,ds:[PozVrat]
         mov       al,20                    ; poçet pozic
         mul       dh                       ; pęepoçet ęádku na offset
         add       al,dl
         adc       ah,0
         add       ax,offset Pole
         xchg      ax,si                    ; SI <- adresa v poli
         mov       al,ds:[si]
         cmp       al,VRA
         jb        OpenVr8
         cmp       al,VRA+5
         jae       OpenVr8

         inc       ax
         mov       ds:[si],al               ; nová fáze vrat
         call      DispObr

OpenVr8: pop       si
         pop       dx
         pop       cx
         pop       ax
         ret

OpenVrat ENDP

; -----------------------------------------------------------------------------
;        zvśĘení fáze objektľ
; -----------------------------------------------------------------------------

IncFaze  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      cx
         push      dx
         push      si

; ------ obsluha objektľ

         mov       dh,0
         mov       si,offset Pole
         inc       byte ptr ds:[Faze]       ; çítaç fází
         cmp       byte ptr ds:[Faze],3
         jb        IncFaze1
         mov       byte ptr ds:[Faze],0
IncFaze1:mov       dl,0
IncFaze2:cld
         lodsb
         cmp       al,VECI
         jae       IncFaze3
         cmp       al,LO1
         jb        IncFaze5
         cmp       al,LOC
         ja        IncFaze5
         cmp       byte ptr ds:[MapVlak],0
         je        IncFaze5
         sub       al,LO1
         and       al,3
         mov       ah,ds:[Faze]
         shl       ah,1
         shl       ah,1
         add       al,ah
         add       al,LO1
         jmp       short IncFaze4
IncFaze3:inc       ax                       ; zvśĘení fáze
         cmp       byte ptr ds:[Faze],0
         jne       IncFaze4
         sub       al,3
IncFaze4:mov       ds:[si-1],al
         call      DispObr
IncFaze5:inc       dx
         cmp       dl,20
         jne       IncFaze2
         inc       dh
         cmp       dh,12
         jne       IncFaze1

; ------ návrat registrľ

         pop       si
         pop       dx
         pop       cx
         pop       ax
         ret

IncFaze  ENDP

; -----------------------------------------------------------------------------
;        çítání çasu pro jeden krok (CY=není krok)
; -----------------------------------------------------------------------------
;■
TestTime PROC      NEAR

         sti

         push      cx
         mov       cx,1
         call      Cekej
         pop       cx

         cmp       word ptr ds:[CitSound],0
         je        TestTim1

         dec       word ptr ds:[CitSound]
         jnz       TestTim0
TestT05: call      SoundOff
         jmp       short TestTim1

TestTim0:
         push      ax
         push      si
         mov       si,ds:[AdrSound]
         cld
         lodsw
         mov       ds:[AdrSound],si
         call      SetSound

         pop       si
         pop       ax

TestTim1:

         push      ax
         push      ds
         xor       ax,ax
         mov       ds,ax
         mov       ax,ds:[46ch]
         pop       ds
         sub       ax,ds:[LastTime]

IFDEF    DEBUG
         cmp       ax,3                     ; krok
ELSE
         cmp       ax,2                     ; krok
ENDIF

         jb        TestTim3                 ; není krok
         add       ds:[LastTime],ax         ; zvśĘení çítaçe çasu
         clc                                ; pęíznak kroku
TestTim3:pop       ax
         ret

TestTime ENDP

; -----------------------------------------------------------------------------
;        posun vlaku ve smłru DX (DH=0,1,-1, DL=0,1,-1)
; -----------------------------------------------------------------------------
;■
PosVlak  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      bx
         push      cx
         push      dx
         push      si
         push      di

; ------ pęíprava registrľ

         mov       si,offset MapVlak
         add       dl,ds:[si+1]             ; nová souęadnice lokomotivy
         add       dh,ds:[si+2]

; ------ posun souęadnic objektu

PosVlak2:mov       cx,ds:[si+1]             ; úschova starśch souęadnic
         mov       ds:[si+1],dx             ; nová souęadnice objektu

; ------ stanovení nové fáze objektu

         mov       al,ds:[si]               ; báze objektu
         cmp       cl,-1                    ; je pozice známá ?
         jne       PosVlk22                 ; pozice je známá
         add       al,bh                    ; posun fáze
         jmp       short PosVlak4
PosVlk22:mov       ah,dl                    ; nová pozice
         mov       bh,0                     ; vlevo
         sub       ah,cl                    ; posun pozice
         je        PosVlak3                 ; pozice se nezmłnila
         js        PosVlak4                 ; posun vlevo
         mov       bh,2                     ; vpravo
         add       al,2
         jmp       short PosVlak4           ; posun vpravo
PosVlak3:inc       ax                       ; posun nahoru
         mov       bh,1                     ; nahoru
         mov       ah,dh                    ; novś ęádek
         sub       ah,ch                    ; posun ęádku
         js        PosVlak4                 ; je posun nahoru
         add       al,2                     ; jinak posun dolľ
         mov       bh,3                     ; dolľ

; ------ zobrazení objektu na nové pozici

PosVlak4:call      DispObr                  ; zobrazení obrázku

; ------ uloĹení objektu do mapy

         push      ax
         mov       al,20                    ; poçet pozic
         mul       dh                       ; pęepoçet ęádku na offset
         add       al,dl
         adc       ah,0
         add       ax,offset Pole
         xchg      ax,di                    ; DI <- adresa v poli
         pop       ax
         xchg      al,ds:[di]               ; uloĹení objektu do mapy

; ------ pęi zruĘení vłci vytvoęení nového vagonu

         sub       al,VECI                  ; byla to vłc ?
         jb        PosVlak6                 ; nebyla to vłc

         dec       word ptr ds:[CitVeci]    ; çítání vłcí
         cmp       byte ptr ds:[AktScen],0  ; je DEMO scéna ?
         je        PosVla42                 ; je DEMO scéna
         cmp       word ptr ds:[Skore],-1
         je        PosVla41
         cmp       word ptr ds:[Autom],0    ; je automat ?
         jne       PosVla41                 ; je automat
         inc       word ptr ds:[Skore]
PosVla41:call      DispSkor                 ; zobrazení skóre
PosVla42:mov       ah,0
         mov       bl,3
         div       bl                       ; çíslo vłci
         shl       al,1
         shl       al,1                     ; vagon * 4
         add       al,VAGONY                ; çíslo vagonu
         push      si
PosVlak5:add       si,3
         cmp       byte ptr ds:[si],0
         jne       PosVlak5
         mov       ds:[si],al
         mov       word ptr ds:[si+1],-1
         mov       byte ptr ds:[si+3],0
         pop       si

; ------ pęíprava pro dalĘí objekt

PosVlak6:add       si,3                     ; adresa dalĘího objektu
         mov       dx,cx                    ; stará pozice pęedeĘlého objektu
         mov       al,0
         cmp       ds:[si],al               ; je jiĹ konec vlaku ?
         je        PosVlak7
         jmp       PosVlak2                 ; není konec - dalĘí vagon

; ------ vymazání posledního vagonu

PosVlak7:cmp       dl,-1
         je        PosVlak8
         call      DispObr                  ; vymazání posledního vagonu
         mov       al,20                    ; poçet pozic
         mul       dh                       ; pęepoçet ęádku na offset
         add       al,dl
         adc       ah,0
         add       ax,offset Pole
         xchg      ax,di                    ; DI <- adresa v poli
         mov       byte ptr ds:[di],0

; ------ návrat registrľ

PosVlak8:pop       di
         pop       si
         pop       dx
         pop       cx
         pop       bx
         pop       ax
         ret

PosVlak  ENDP

; -----------------------------------------------------------------------------
;        inicializace scény AL pro hru
; -----------------------------------------------------------------------------

InitScen PROC      NEAR

; ------ nová inicializace hodin (kdyby nłkdo pęepnul TURBO)

         call      CekInit                  ; inicializace hodin

; ------ úschova registrľ

InitScn0:push      ax
         push      cx
         push      dx
         push      si
         push      di
         push      es

; ------ pęenesení definice scény

         cld
         push      ds
         pop       es                       ; ES <- datovś segment

         push      ds
         mov       ah,0
         shl       ax,1                     ; AX = offset adresy
         xchg      ax,si
         mov       si,ds:[si+AdrScen]       ; adresa scény
         mov       ax,SEG ScenSegm          ; AX <- segment scén
         mov       ds,ax                    ; DS <- segment scén
         mov       di,offset Pole           ; zaçátek pole
         mov       cx,12*20                 ; velikost pole
InitScn1:lodsb
         cmp       al," "
         jbe       InitScn1
         cmp       al,"!"
         je        InitScn2
         cmp       al,";"
         jne       InitScn3
InitScn2:lodsb
         cmp       al,10
         jne       InitScn2
         jmp       short InitScn1

InitScn3:mov       ah,LO1
         cmp       al,"$"
         je        InitSc38
         mov       ah,VRA
         cmp       al,"@"
         je        InitSc38
         mov       ah,ZED
         cmp       al,"#"
         je        InitSc38

         cmp       al,"a"
         jb        InitSc32
         cmp       al,"z"
         ja        InitSc32
         sub       al,32
InitSc32:sub       al,"A"
         jb        InitSc37
         cmp       al,POCVECI
         jae       InitSc37
         mov       ah,3
         mul       ah
         add       al,VECI
         jmp       short InitSc39

InitSc37:mov       ah,0                     ; jinak neplatnś

InitSc38:mov       al,ah
InitSc39:stosb
         loop      InitScn1
         pop       ds

; ------ inicializace scény

         mov       word ptr ds:[CitVeci],0  ; çítaç vłcí - není Ĺádná vłc
         mov       dh,0                     ; ukazatel çísla ęádku
         mov       si,offset Pole           ; definice hracího pole
InitScn4:mov       dl,0                     ; ukazatel çísla pozice
InitScn5:lodsb                              ; naçtení bajtu definice
         cmp       al,VRA                   ; jsou to zavęená vrata ?
         jne       InitSc52                 ; nejsou to vrata
         mov       ds:[PozVrat],dx          ; pozice vrat
InitSc52:cmp       al,VECI                  ; je to vłc ?
         jb        InitScn6                 ; není to vłc
         inc       word ptr ds:[CitVeci]    ; çítaç vłcí
InitScn6:cmp       al,LO1                   ; je to lokomotiva ?
         jne       InitScn7
         mov       ds:[MapVlak],al
         mov       byte ptr ds:[si-1],LO3
         mov       word ptr ds:[MapVlak+1],dx ; souęadnice lokomotivy
InitScn7:inc       dx                       ; zvśĘení pozice na ęádku
         cmp       dl,20                    ; je jiĹ konec ęádku ?
         jne       InitScn5                 ; není jeĘtł konec ęádku
         inc       dh                       ; zvśĘení ukazatele ęádku
         cmp       dh,12                    ; je jiĹ poslední ęádek ?
         jne       InitScn4                 ; není jeĘtł poslední ęádek

         mov       byte ptr ds:[MapVlak+3],0  ; oznaçení konce vlaku
         mov       byte ptr ds:[Faze],0     ; ukazatel fáze
         mov       word ptr ds:[Smer],0     ; smłr pohybu (= stojí)

; ------ návrat registrľ

         pop       es
         pop       di
         pop       si
         pop       dx
         pop       cx
         pop       ax
         ret

InitScen ENDP

; -----------------------------------------------------------------------------
;        inicializace adres obrázkľ
; -----------------------------------------------------------------------------
;■
InitObr  PROC      NEAR

DELLO    EQU       16*40*4                  ; délka jednoho ęádku obrázkľ

; ------ ukládací adresa do bufferu

         cld
         mov       di,offset AdrObr         ; buffer adres obrázkľ
         push      ds
         pop       es

; ------ adresa tmy

         mov       ax,7*DELLO + 12*2 + 6*2 + 2 ; tma je za nápisem
         stosw

; ------ lokomotiva - fáze 1 aĹ 3

         mov       ax,7*DELLO
         mov       cx,3*4                   ; 2 fáze po 4 obrázcích
         call      InitObrA                 ; uloĹení adres

; ------ sráĹka - 10 fází

         mov       ax,8*DELLO
         mov       cl,10
         call      InitObrA                 ; uloĹení adres

; ------ zeâ

         mov       ax,7*DELLO + 12*2 + 6*2
         stosw

; ------ vrata - 6 fází

         mov       ax,7*DELLO + 12*2
         mov       cl,6
         call      InitObrA                 ; uloĹení adres

; ------ vagony

         mov       ax,3*16*4*40
         mov       cx,POCVECI               ; poçet vłcí
InitObr4:push      ax
         stosw
         add       ax,16*4*40
         stosw
         add       ax,16*4*40
         stosw
         add       ax,16*4*40
         stosw
         pop       ax
         inc       ax
         inc       ax
         loop      InitObr4

; ------ vłci

         xor       ax,ax
         mov       cx,POCVECI               ; poçet vłcí
InitObr6:push      ax
         stosw
         add       ax,16*4*40
         stosw
         add       ax,16*4*40
         stosw
         pop       ax
         inc       ax
         inc       ax
         loop      InitObr6
         ret

InitObr  ENDP

; ------ uloĹení CX adres vedle sebe

InitObrA:stosw
         inc       ax
         inc       ax
         loop      InitObrA
         ret

; -----------------------------------------------------------------------------
;        zobrazení obrázku AL na pozici DL, ęádek DH
; -----------------------------------------------------------------------------
;■
DispObr  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      bx
         push      cx
         push      dx
         push      si
         push      di
         push      ds
         push      es

; ------ adresa obrázku -> DS:SI

         mov       es,ds:[SegmVRAM]         ; ES <- adresa ve videopamłti
         mov       ah,0
         shl       ax,1                     ; obrázek * 2
         xchg      ax,bx                    ; BX <- offset v tabulce
         mov       si,ds:[bx+AdrObr]        ; adresa obrázku

; ------ adresa k uloĹení obrázku

         mov       cx,dx                    ; úschova DX
         mov       dl,dh
         mov       dh,0
         mov       ax,16*40                 ; offset ęádku
         mul       dx                       ; pęepoçet ęádku na offset
         mov       ch,0
         shl       cx,1                     ; pęepoçet pozice na offset
         add       ax,cx                    ; adresa ve videopamłti
         xchg      ax,di                    ; DI <- adresa ve videopamłti
         cld

; ------ rozliĘení, zda je karta Hercules

         cmp       byte ptr ds:[Hercules],0 ; je to karta Hercules ?
         mov       ax,SEG ObrSegm
         mov       ds,ax                    ; DS <- segment obrázkľ
         je        DispObr7                 ; není karta Hercules

; ------ pęíprava k zobrazení znaku Hercules

         call      KorVRAM                  ; korekce adresy pro Hercules

; ------ zobrazení první roviny obrázku

         mov       cx,16                    ; poçet linek
         push      si
         push      di
DispObr2:movsw                              ; pęenos jedné linky
         add       di,2000h-2
         jns       DispObr3
         and       di,7fffh                 ; korekce zpłt na zaçátek
         add       di,80                    ; adresa dalĘí linky znaku
DispObr3:add       si,4*40-2
         loop      DispObr2
         pop       di
         pop       si

; ------ zobrazení dalĘích rovin obrázku

         mov       ah,3                     ; poçet rovin k zobrazení
DispObr4:push      ax

         add       si,40
         mov       cx,16                    ; poçet linek
         push      si
         push      di
DispObr5:lodsw                              ; pęenos jedné linky
         or        es:[di],ax
         add       di,2000h
         jns       DispObr6
         and       di,7fffh                 ; korekce zpłt na zaçátek
         add       di,80                    ; adresa dalĘí linky znaku
DispObr6:add       si,4*40-2
         loop      DispObr5
         pop       di
         pop       si

         pop       ax
         dec       ah
         jnz       DispObr4
         jmp       short DispObrA

; ------ pęíprava k zobrazení obrázku

DispObr7:mov       dx,3c4h
         mov       al,2
         out       dx,al                    ; volba registru zápisovśch rovin
         mov       ah,1                     ; ukazatel zápisové roviny
         inc       dx

; ------ zobrazení jedné roviny obrázku

DispObr8:mov       al,ah
         out       dx,al                    ; volba zápisové roviny
         mov       cx,16                    ; poçet linek
         push      si
         push      di
DispObr9:movsw                              ; pęenos jedné linky
         add       di,40-2
         add       si,4*40-2
         loop      DispObr9
         pop       di
         pop       si

; ------ pęíprava pro dalĘí rovinu

         add       si,40
         shl       ah,1
         cmp       ah,10h
         jne       DispObr8                 ; dalĘí rovina

; ------ návrat registrľ

DispObrA:pop       es
         pop       ds
         pop       di
         pop       si
         pop       dx
         pop       cx
         pop       bx
         pop       ax
         ret

DispObr  ENDP

; -----------------------------------------------------------------------------
;        zobrazení titulku
; -----------------------------------------------------------------------------

DispTit  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      bx
         push      cx
         push      dx
         push      si
         push      di
         push      ds
         push      es

; ------ pęíprava k zobrazení titulku

         mov       bl,ds:[CitTit]           ; çítaç titulku
         mov       si,(200-16)*40*4
         mov       di,9*16*40 + 2
         mov       es,ds:[SegmVRAM]         ; segment videopamłti
         cld

; ------ rozliĘení, zda je karta Hercules

         cmp       byte ptr ds:[Hercules],0 ; je to karta Hercules ?
         mov       ax,SEG ObrSegm
         mov       ds,ax
         je        DispTit6                 ; není karta Hercules

; ------ pęíprava k zobrazení znaku Hercules

         call      KorVRAM                  ; korekce adresy pro Hercules

; ------ zobrazení první roviny

         mov       cx,16                    ; poçet linek

         push      di
         push      si

DispTit2:push      cx
         push      si
         push      di

         mov       cl,bl                    ; çítaç titulku
         rep       movsb                    ; pęenos jedné linky

         pop       di
         pop       si
         pop       cx
         add       si,40*4

         add       di,2000h                 ; zvśĘení adresy videopamłti
         jns       DispTit3                 ; není pęeteçení 4 linek
         and       di,7fffh                 ; korekce zpłt na zaçátek
         add       di,80                    ; adresa dalĘí linky znaku
DispTit3:loop      DispTit2

         pop       si
         pop       di

; ------ zobrazení dalĘích rovin

         mov       ah,3
DispTit4:add       si,40                    ; dalĘí rovina
         mov       cx,16                    ; poçet linek

         push      di
         push      si

DispTit5:push      cx
         push      si
         push      di

         mov       cl,bl                    ; çítaç titulku
         jcxz      DispTi56
DispTi52:lodsb
         or        es:[di],al
         inc       di
         loop      DispTi52

DispTi56:pop       di
         pop       si
         pop       cx
         add       si,40*4

         add       di,2000h                 ; zvśĘení adresy videopamłti
         jns       DispTi58                 ; není pęeteçení 4 linek
         and       di,7fffh                 ; korekce zpłt na zaçátek
         add       di,80                    ; adresa dalĘí linky znaku
DispTi58:loop      DispTit5

         pop       si
         pop       di

         dec       ah
         jnz       DispTit4
         jmp       short DispTit9

; ------ pęíprava k zobrazení titulku

DispTit6:mov       dx,3c4h
         mov       al,2
         out       dx,al                    ; volba registru zápisovśch rovin
         mov       ah,1                     ; ukazatel zápisové roviny
         inc       dx

; ------ zobrazení jedné roviny titulku

DispTit7:mov       al,ah
         out       dx,al                    ; volba zápisové roviny
         mov       cx,16                    ; poçet linek

         push      di
         push      si

DispTit8:push      cx
         push      si
         push      di

         mov       cl,bl                    ; çítaç titulku
         rep       movsb                    ; pęenos jedné linky

         pop       di
         pop       si
         pop       cx
         add       si,40*4
         add       di,40

         loop      DispTit8

         pop       si
         pop       di

; ------ pęíprava pro dalĘí rovinu

         add       si,40
         shl       ah,1
         cmp       ah,10h
         jne       DispTit7                 ; dalĘí rovina

; ------ návrat registrľ

DispTit9:pop       es
         pop       ds
         pop       di
         pop       si
         pop       dx
         pop       cx
         pop       bx
         pop       ax
         ret

DispTit  ENDP

; -----------------------------------------------------------------------------
;        zobrazení çísla AX (adresa DI, barva CH)
; -----------------------------------------------------------------------------

DispNum  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      bx
         push      cx
         push      dx
         push      si

; ------ dekódování çísla do zásobníku

         xor       bx,bx                    ; çítaç znakľ
         mov       si,10
DispNum1:xor       dx,dx
         div       si
         push      dx
         inc       bx
         or        ax,ax
         jnz       DispNum1

; ------ zobrazení çísla

DispNum3:pop       ax
         add       al,"0"
         mov       ah,ch
         call      DispChr
         dec       bx
         jnz       DispNum3

; ------ návrat registrľ

         pop       si
         pop       dx
         pop       cx
         pop       bx
         pop       ax
         ret

DispNum  ENDP

; -----------------------------------------------------------------------------
;        zobrazení hláĘení pęi sráĹce
; -----------------------------------------------------------------------------
;■
DispKec  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      bx
         push      cx
         push      dx
         push      si
         push      di

; ------ náhodné çíslo

         sti
DispKec1:push      ds
         xor       dx,dx
         mov       ds,dx
         mov       dx,ds:[46ch]             ; çasovaç
         pop       ds
         xor       dx,ds:[CitKec]
         rol       dx,1
         mov       ds:[CitKec],dx
         and       dx,3fh                   ; asi tak omezení
         inc       dx

; ------ nalezení textu -> DS:SI, délka CX

         cld
         mov       di,offset TabKec         ; tabulka textľ
DispKec2:mov       si,di                    ; SI <- adresa dalĘího textu
         xor       cx,cx                    ; CX <- 0 çítaç délky textu
         cmp       byte ptr ds:[si],0       ; je dalĘí text ?
         je        DispKec1                 ; není dalĘí text
DispKec3:mov       al,ds:[di]
         inc       di
         inc       cx
         cmp       al,0
         jne       DispKec3
         dec       dx                       ; çítaç textľ
         jnz       DispKec2                 ; dalĘí text

; ------ zobrazení textu (CX=délka textu + 1)

         mov       ax,40-1
         sub       al,cl                    ; zbytek na okraje
         shr       al,1                     ; poloviçní pozice
         add       ax,4*40
         xchg      ax,di
         mov       ax,10*256 + " "
         call      DispChr                  ; úvodní mezera
         call      DispTxt                  ; zobrazení textu hláĘení
         mov       al," "
         call      DispChr                  ; závłreçná mezera

; ------ návrat registrľ

         pop       di
         pop       si
         pop       dx
         pop       cx
         pop       bx
         pop       ax
         ret

DispKec  ENDP

; -----------------------------------------------------------------------------
;        zobrazení textu SI (barva AH, uloĹení DI)
; -----------------------------------------------------------------------------

DispTxt  PROC      NEAR

DispTxt1:cld
         lodsb
         cmp       al,0
         je        DispTxt2
         call      DispChr
         jmp       short DispTxt1

DispTxt2:ret

DispTxt  ENDP

; -----------------------------------------------------------------------------
;        zobrazení znaku AX (AH: bit7=inverze) na adrese DI
; -----------------------------------------------------------------------------
;■
DispChr  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      cx
         push      dx
         push      si
         push      di
         push      es

         mov       ch,ah                    ; barva

; ------ adresa znaku v tabulce fontľ -> DS:SI

         mov       ah,8                     ; poçet bajtľ na znak
         mul       ah                       ; offset znaku ve fontech
         add       ax,offset Font08         ; adresa znaku ve fontech
         xchg      ax,si                    ; SI <- adresa znaku
         cld

; ------ rozliĘení, zda je karta Hercules

         mov       es,ds:[SegmVRAM]         ; segment videopamłti
         cmp       byte ptr ds:[Hercules],0 ; je to karta Hercules ?
         je        DispChr5                 ; není karta Hercules

; ------ pęíprava k zobrazení znaku Hercules

         call      KorVRAM                  ; korekce adresy pro Hercules
         or        ch,ch                    ; je inverze ?
         mov       cx,8                     ; poçet linek znaku
         js        DispChr3                 ; je inverzní barva

; ------ zobrazení bílé barvy

DispChr1:movsb                              ; bajt znaku
         add       di,2000h-1               ; zvśĘení adresy videopamłti
         jns       DispChr2                 ; není pęeteçení 4 linek
         and       di,7fffh                 ; korekce zpłt na zaçátek
         add       di,80                    ; adresa dalĘí linky znaku
DispChr2:loop      DispChr1                 ; zobrazení dalĘí linky znaku
         jmp       short DispChr9

; ------ zobrazení çerné barvy

DispChr3:lodsb                              ; bajt znaku
         not       al
         stosb
         add       di,2000h-1               ; zvśĘení adresy videopamłti
         jns       DispChr4                 ; není pęeteçení 4 linek
         and       di,7fffh                 ; korekce zpłt na zaçátek
         add       di,80                    ; adresa dalĘí linky znaku
DispChr4:loop      DispChr3                 ; zobrazení dalĘí linky znaku
         jmp       short DispChr9

; ------ nastavení zápisu do vĘech rovin

DispChr5:mov       dx,3c4h
         mov       al,2
         out       dx,al                    ; volba registru 2
         inc       dx
         mov       al,0fh                   ; zápis do vĘech rovin
         out       dx,al                    ; nastavení vĘech rovin

; ------ nastavení barvy znaku

         mov       dx,3ceh
         mov       al,0                     ; registr 0
         out       dx,al                    ; volba registru 0
         inc       dx
         mov       al,0                     ; çerná barva
         out       dx,al                    ; nastavení barvy znaku
         dec       dx

; ------ nastavení volby rovin

         mov       al,1                     ; registr 1
         out       dx,al                    ; volba registru 1
         mov       al,ch                    ; poĹadovaná barva znaku
         not       al                       ; bity 0 budou podle registru 0 çerné
         inc       dx
         out       dx,al                    ; volba rovin
         dec       dx

; ------ registr bitové masky

         mov       al,8                     ; registr 8
         out       dx,al                    ; volba registru 8
         inc       dx
         mov       al,0ffh
         out       dx,al                    ; vĘechny bity

; ------ zobrazení znaku

         mov       ah,ch
         mov       cx,8                     ; poçet linek znaku
DispChr6:lodsb                              ; bajt znaku
         or        ah,ah
         jns       DispCh62
         not       al
DispCh62:xchg      al,es:[di]               ; zápis znaku
DispCh64:add       di,40                    ; adresa dalĘí linky znaku
         loop      DispChr6                 ; zobrazení dalĘí linky znaku

; ------ návrat videoregistrľ

         dec       dx
         mov       al,1                     ; registr 1
         out       dx,al                    ; volba registru 1
         mov       al,0                     ; vĘechny roviny podle dat
         inc       dx
         out       dx,al                    ; volba rovin

; ------ návrat registrľ

DispChr9:pop       es
         pop       di
         pop       si
         pop       dx
         pop       cx
         pop       ax
         inc       di                       ; zvśĘení ukládací adresy
         ret

DispChr  ENDP

; -----------------------------------------------------------------------------
;        nastavení zvukového generátoru na AX
; -----------------------------------------------------------------------------

SetSound PROC      NEAR

         push      ax
         cmp       byte ptr ds:[Zvuk],0
         je        SetSnd9
         cli
         mov       al,0b6h
         out       [43h],al
         pop       ax
         push      ax
         out       [42h],al                 ; LOW
         xchg      ah,al
         out       [42h],al                 ; HIGH
         in        al,[61h]
         or        al,3
         out       [61h],al
         sti
SetSnd9: pop       ax
         ret

SetSound ENDP

; -----------------------------------------------------------------------------
;        vypnutí zvukového generátoru
; -----------------------------------------------------------------------------

SoundOff PROC      NEAR

         push      ax
         in        al,[61h]
         and       al,not 3
         out       [61h],al
         pop       ax
         ret

SoundOff ENDP

; -----------------------------------------------------------------------------
;        cejchování hodin
; -----------------------------------------------------------------------------
; VSTUP: DS=datovś segment
; -----------------------------------------------------------------------------

CekInit  PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      bx
         push      dx
         push      di

         push      ds

; ------ pęíprava registrľ

         sti
         xor       ax,ax                    ; AX <- 0
         mov       ds,ax                    ; DS <- 0
         xor       dx,dx                    ; DX <- 0
         mov       di,46ch                  ; adresa çasovaçe BIOS

; ------ çekání na zaçátek impulsu hodin

         mov       bx,ds:[di]               ; aktuální stav hodin
CekInit1:cmp       bx,ds:[di]               ; zmłnily se hodiny ?
         je        CekInit1                 ; çekání na zaçátek hodin

; ------ młęení çasu

         mov       bx,ds:[di]               ; novś aktuální stav hodin
         EVEN                               ; zarovnání na sudou adresu
CekInit2:add       ax,1                     ; çítaç niĹĘího slova çasu
         adc       dx,0                     ; pęenos do vyĘĘího slova
         cmp       bx,ds:[di]               ; byla zmłna ?
         je        CekInit2                 ; çekání na zmłnu hodin

; ------ vśpoçet konstanty

         mov       bx,55                    ; dłlitel
         cmp       dx,bx                    ; pęeteçení çísla ?
         jb        CekInit3                 ; není pęeteçení çísla
         mov       dx,54                    ; omezení çísla
CekInit3:div       bx                       ; vśpoçet konstanty

; ------ uloĹení konstanty pro 1 ms

         or        ax,ax                    ; je = 0 ?
         jnz       CekInit4                 ; není = 0
         inc       ax                       ; korekce na 1
CekInit4:pop       ds
         mov       ds:[Cit1ms],ax           ; konstanta hodin pro 1 ms

; ------ návrat registrľ

         pop       di
         pop       dx
         pop       bx
         pop       ax
         ret

CekInit  ENDP

; -----------------------------------------------------------------------------
;        çekání na uplynutí zadaného çasu
; -----------------------------------------------------------------------------
; VSTUP: CX=poĹadovaná doba v milisekundách
;        DS=datovś segment
; -----------------------------------------------------------------------------

Cekej    PROC      NEAR

; ------ úschova registrľ

         push      ax
         push      bx
         push      cx
         push      dx
         push      di

; ------ çekání po zadanou dobu

         jcxz      Cekej9                   ; není Ĺádné çekání
         mov       di,offset Cit1ms         ; konstanta hodin
Cekej1:  xor       ax,ax                    ; AX <- 0 niĹĘí slovo çítaçe hodin
         xor       dx,dx                    ; DX <- 0 vyĘĘí slovo çítaçe hodin

; ------ çítání doby 1 ms

         EVEN                               ; zarovnání na sudou adresu
Cekej2:  add       ax,1                     ; çítaç niĹĘího slova çasu
         adc       dx,0                     ; pęenos do vyĘĘího slova
         cmp       ax,ds:[di]               ; dosaĹeno doby 1 ms ?
         jne       Cekej2                   ; çítání doby 1 ms

         loop      Cekej1                   ; çekání na dalĘí 1 ms

; ------ návrat registrľ

Cekej9:  pop       di
         pop       dx
         pop       cx
         pop       bx
         pop       ax
         ret

Cekej    ENDP

; -----------------------------------------------------------------------------
;        vyprázdnłní bufferu klávesnice
; -----------------------------------------------------------------------------

FlushKey PROC      NEAR

         push      ax
FlushKe2:mov       ah,1
         int       16h
         jz        FlushKe3
         mov       ah,0
         int       16h
         jmp       short FlushKe2
FlushKe3:pop       ax
         ret

FlushKey ENDP

; -----------------------------------------------------------------------------
;        korekce adresy ve videopamłti DI pro HERCULES
; -----------------------------------------------------------------------------

KorVRAM  PROC      NEAR

         push      bx
         push      dx
         push      ax

         xor       dx,dx                    ; DX <- 0
         xchg      ax,di                    ; AX <- adresa ve videopamłti
         mov       bx,40                    ; poçet bajtľ na videolinku
         div       bx                       ; AX <- çíslo videolinky
         mov       di,dx                    ; DI <- offset na videolince

         xor       dx,dx                    ; DX <- 0
         mov       bx,4
         div       bx                       ; AX <- çíslo linky / 4, DX <- zbytek

         mov       bx,dx                    ; BX <- çíslo linky 0 aĹ 3
         mov       dx,80                    ; poçet bajtľ na linku
         mul       dx                       ; pęepoçet na adresu
         add       di,ax                    ; DI <- adresa ve videopamłti

         mov       ax,bx                    ; AX <- çíslo sekce po 2000h
         mov       dx,2000h                 ; poçet bajtľ na sekci
         mul       dx
         add       ax,(((350-200)/2)/4)*80+20
         add       di,ax                    ; DI <- adresa sekce

         pop       ax
         pop       dx
         pop       bx
         ret

KorVRAM  ENDP

; -----------------------------------------------------------------------------
;        inicializace videomódu (CY=chyba, nepodporovaná videokarta)
; -----------------------------------------------------------------------------

InitVMod PROC      NEAR

; ------ úschova aktivního videomódu

         mov       ah,0fh
         call      Int10                    ; poskytnutí aktivního videomódu
         mov       ds:[OldVMod],al          ; úschova videomódu

; ------ test, zda je grafická karta EGA/VGA

         mov       ah,12h                   ; funkce poskytnutí informací EGA
         mov       bx,5810h                 ; podsluĹba informací o EGA
         call      Int10                    ; poskytnutí informací o EGA
         cmp       bh,2
         ja        InitVMd2                 ; není karta EGA/VGA
         cmp       bl,5
         ja        InitVMd2                 ; není karta EGA/VGA

; ------ nastavení grafického módu pro EGA a VGA

         mov       ax,13                    ; poĹadovanś videomód 13
         call      Int10                    ; nastavení videomódu 13
         mov       ah,0fh
         call      Int10                    ; poskytnutí aktivního videomódu
         cmp       al,13                    ; je poĹadovanś videomód ?
         je        InitVMd7                 ; videomód nastaven OK

; ------ nastavení videomódu pro Hercules

InitVMd2:cmp       byte ptr ds:[OldVMod],7  ; je videomód 7 ?
         je        InitVMd4                 ; je videomód 7

         push      ds
         xor       ax,ax
         mov       ds,ax
         cmp       word ptr ds:[463h],3b4h  ; je emulátor CGA pro Hercules ?
         pop       ds
         jne       InitVMd8                 ; chyba - je asi karta CGA

InitVMd4:mov       ax,7
         call      Int10                    ; nastavení MONO videomódu
         mov       ah,0fh
         call      Int10                    ; poskytnutí videomódu
         cmp       al,7                     ; nastaven videomód 7 ?
         jne       InitVMd8                 ; chyba - videomód nenastaven

; ------ nastavení grafického videomódu Hercules

         inc       byte ptr ds:[Hercules]   ; pęíznak videokarty Hercules
         call      InitHerc                 ; inicializace videomódu Hercules
InitVMd7:clc
         ret

InitVMd8:stc
InitVMd9:ret

InitVMod ENDP

; -----------------------------------------------------------------------------
;        inicializace videokarty HERCULES (neuchovává registry, jen DS !)
; -----------------------------------------------------------------------------

InitHerc PROC      NEAR

         cli                                ; zákaz pęeruĘení

; ------ povolení pęepnutí adresy pamłti, adresa je 0b000h

         mov       al,3
         mov       dx,3bfh
         out       dx,al                    ; nastavení registru kompatibility

; ------ nastavení grafického módu, videosignál blokován

         mov       al,2
         mov       dl,0b8h
         out       dx,al                    ; nastavení ęídicího registru módu

; ------ nastavení ęídicích registrľ CRT

         mov       dl,0b4h
         mov       si,offset ITabHerc       ; inicializaçní tabulka pro Hercules
         xor       ah,ah                    ; ukazatel çísla registru
         cld
InitHrc2:mov       al,ah                    ; çíslo registru
         out       dx,al                    ; nastavení çísla registru
         lodsb
         inc       dx
         out       dx,al                    ; data pro nastavení registru
         dec       dx
         inc       ah
         cmp       ah,12
         jb        InitHrc2                 ; dalĘí registr

; ------ povolení videosignálu, nastavení grafického módu

         mov       al,0ah
         mov       dx,3b8h
         out       dx,al                    ; nastavení ęídicího registru módu

; ------ vymazání videopamłti (je CLD !)

         sti
         mov       cx,4000h                 ; délka videopamłti (ve slovech)
         mov       ax,0b000h                ; segment videopamłti
         mov       ds:[SegmVRAM],ax         ; segment videopamłti
         mov       es,ax
         xor       ax,ax                    ; mazací slovo
         xor       di,di
         rep       stosw                    ; vymazání videopamłti
         ret

InitHerc ENDP

; -----------------------------------------------------------------------------
;        obsluha INT 10h s úschovou registrľ
; -----------------------------------------------------------------------------

Int10    PROC      NEAR

         pushf
         push      si
         push      di
         push      bp
         push      ds
         push      es

         int       10h

         pop       es
         pop       ds
         pop       bp
         pop       di
         pop       si
         popf
         ret

Int10    ENDP

Code     ENDS

; *****************************************************************************
;
;                               Data
;
; *****************************************************************************
;■
Data     SEGMENT
Font08   label     byte
INCLUDE  FONT08.ASM

CardTxt  db        'Lituji, program vyzaduje grafikou kartu EGA, VGA nebo Hercules !',13,10,'$'
PCXTxt   db        'CHYBA - nenalezen (nebo poskozen) soubor .PCX !',13,10,'$'
SCNTxt   db        'CHYBA - nenalezen (nebo poskozen) soubor .SCN !',13,10,'$'

UvTxt    dw        0                        ; adresa úvodního textu

; ------ tabulka pro nastavení ęídicích registrľ CRT karty Hercules

ITabHerc LABEL     BYTE
         db        53                       ; 0:celkovś poçet znakľ na ęádek-1
         db        40                       ; 1:poçet vidit. znakľ na ęádek
         db        44                       ; 2:poçátek horiz. zatemnłní
         db        7                        ; 3:poçet znakľ na synchronizaci

         db        91                       ; 4:celk. poçet vert. ęádkľ-1 (363)
         db        1                        ; 5:poçet linek + k poçtu ęádkľ
         db        88                       ; 6:poçet viditelnśch ęádkľ (300)
         db        88                       ; 7:ęádka zpłtného błhu (345)
         db        2                        ; 8:1=prokládání, 2=normal
         db        3                        ; 9:poçet linek na znak - 1 (3)

         db        0                        ; 0a:první linka kurzoru
         db        3                        ; 0b:koncová linka kurzoru

SegmVRAM dw        0a000h                   ; segment videopamłti
OldVMod  db        3                        ; uschovanś pľvodní videomód
Hercules db        0                        ; 0 <> pęíznak videokarty Hercules

BuffHes  db        '     '                  ; buffer hesla

                                            ; posun pęi demonstraci
DemoPos  db        19 dup(1,0)
         db        8 dup(0,-1)
         db        3 dup( 19 dup(-1,0), 0,1, 19 dup(1,0), 0,1)
         db        19 dup(-1,0)
         db        0,1, 0,1, 0,1
         db        9 dup(1,0), 0,1
         db        0,0                      ; ukonçení

SkorTxt  db        'SKORE',0
ScenTxt  db        ' SCENA ',0
HeslTxt  db        'F4 HESLO',0
Hes2Txt  db        ' heslo ',0

Bla1Txt  db        '                              ',0
Bla2Txt  db        '  B L A H O P × E J E M E  !  ',0
         db        '   Stal jste se absolutním    ',0
         db        '      vítłzem této hry !      ',0

; ------ hláĘení pęi sráĹce

TabKec   label     byte                     ; max. 34 znakľ !
         db        'Kdo jinému jámu kopá...',0
         db        'A zase vedle...',0
         db        'Tak uĹ to koneçnł vzdejte!',0
         db        'UĹ moc nechybłlo!',0
         db        'A uĹ zase?',0
         db        'To snad dłláte schválnł?',0
         db        'Co takhle se trochu soustęedit?',0
         db        'Dejte si radłji pauzu.',0
         db        'Nezoufejte, to se stane.',0
         db        'Netluçte poçítaç, nemľĹe za to!',0
         db        'Nevolal nłkdo o pomoc?',0
         db        'Pęiznejte si, Ĺe na to jiĹ nemáte!',0
         db        'I vyvalily se vlny zdola...',0
         db        'ĺivot je Ĺivot...',0
         db        'To víte, je to jako v Ĺivotł.',0
         db        'Nebreçte, mohlo to bśt i horĘí!',0
         db        'HA, HA, HA. DOSTAL JSEM Të!',0
         db        'A máĘ co sis zaslouĹil!',0
         db        'Na to jsem se jiĹ dlouho tłĘil!',0
         db        'Nemá tady nłkdo náplast?',0
         db        'A l a r m  !   H O × ő  !',0
         db        'Takhle to asi nemłlo bśt, Ĺe?',0
         db        'Tak kudy to asi bude?',0
         db        'Tudy tedy cesta nevede.',0
         db        'Chtłlo to jen o kousek vedle.',0
         db        'Není to k zbláznłní?',0
         db        'Mnł nenadávejte, já za to nemohu.',0
         db        'Snad pęíĘtł.',0
         db        'Co takhle to zkusit trochu jinak?',0
         db        'Není Ękoda vĘe takhle niçit?',0
         db        'Zkuste si nechat zmłęit vaĘe IQ!',0
         db        'Pozor na krevní tlak!',0
         db        'A nedáte si pokoj a nedáte!',0
         db        'Necítíte kouę?',0
         db        'Zkuste pouĹít tlaçítko RESET!',0
         db        'To byla ale rána!',0
         db        'Snad to nevzdáváte?',0
         db        'Pres eny kej tu kontinjľ...',0
         db        'Chyba lávky, zase nic.',0
         db        'A co jinak doma, vĘichni zdrávi?',0
         db        'Pozvłte si odborného poradce.',0
         db        'Tak dost legrácek a teâ jiĹ váĹnł!',0
         db        'Tak kolik to bylo dnes rumíkľ?',0
         db        'Chybami se çlovłk uçí.',0
         db        0

CitKec   dw        2356h                    ; çítaç náhody pro hláĘení

; ------ çasovaç

         EVEN                               ; zaçíná na sudé adrese jako 0:46ch
Cit1ms   dw        0                        ; konstanta pro dobu 1 ms

Zvuk     db        1                        ; pęíznak zapnutí zvuku
AdrSound dw        0                        ; adresa zvuku
CitSound dw        0                        ; çítaç délky zvuku (0=není)

CitVyb   dw        0                        ; çítaç vśbuchu

TabSLok  dw        166,254,365              ; zvuk lokomotivy
TabSLok0 label     byte

TabSVec  dw        400,600,800,1000,1200,1400,1600,1800,2000,1800,1600,1400,1200,1000,800,600,400,200 ; zvuk vłci
TabSVec0 label     byte

FileName db        128 dup(0)               ; buffer jména souboru
FilePCX  db        'PCX',0                  ; jméno souboru obrázkľ PCX
FileSCN  db        'SCN',0                  ; jméno souboru definice scén SCN

;FilePlay db        '_PLAYSCR.COM',0         ; jméno programu GDEMO ke spuĘtłní
;
;BlokPlay dw        0                        ; adresa segmentu prostęedí
;         dd        BlokPlCm                 ; adresa pęíkazového ęádku
;         dw        5ch                      ; adresa FCB1
;         dw        SEG Code - 1             ; adresa PSP
;         dw        6ch                      ; adresa FCB2
;         dw        SEG Code - 1             ; adresa PSP

BlokPlCm db        0                        ; pęíkazovś ęádek (prázdnś)
         db        13

SegmPSP  dw        0                        ; segment PSP

Smer     dw        0                        ; smłr pohybu

;Demon    db        0                        ; 1=pęíznak demonstrace
Autom    dw        0                        ; ukazatel adresy automatu (0=není)
AutomCek dw        0                        ; çítaç çekání po DEMO

CitTit   db        0                        ; çítaç Ęíęky titulku
CitVeci  dw        0                        ; çítaç vłcí
PozVrat  dw        0                        ; pozice vrat
Skore    dw        0                        ; çítaç skóre

LastTime dw        0                        ; uschovanś poslední ças

Faze     db        0                        ; çítaç fáze

NumScen  dw        0                        ; poçet definovanśch scén (s DEMO)
AktScen  db        1                        ; aktivní scéna

RndUkaz  dw        0                        ; ukazatel pro náhodné çíslo

TabHesel db        5*256 dup(?)             ; tabulka hesel

MapVlak  db        3 * 12*20 dup(?)         ; mapa celého vlaku
                                            ;  0: (1) báze objektu (0=konec)
                                            ;  1: (1) souęadnice X
                                            ;  2: (1) souęadnice Y

Pole     db        12*20 dup(?)             ; hrací pole

Buffer   db        BuffSize dup(?)          ; vstupní buffer souboru

AdrObr   dw        256 dup(?)               ; adresy obrázkľ

AdrScen  dw        256 dup(?)               ; adresy scén

Data     ENDS

; *****************************************************************************
;
;                               Buffer scén
;
; *****************************************************************************

ScenSegm SEGMENT   PARA
         db        0ffffh dup(?)            ; buffer definice scén
ScenSegm ENDS

; *****************************************************************************
;
;                          Buffer obrázkľ
;
; *****************************************************************************

ObrSegm  SEGMENT   PARA
         db        (320/8)*200*4 dup(?)     ; buffer obrázkľ
ObrSegm  ENDS

; *****************************************************************************
;
;                              Zásobník
;
; *****************************************************************************

Zasob    SEGMENT   'STACK' stack
         dw        200h dup(?)
Zasob    ENDS
         END       Start
