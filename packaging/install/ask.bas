10 CLS
20 PRINT "The installation directory already exists."
30 PRINT "Overwrite program and data files?"
40 PRINT "Its user folder and .resumeid will be kept."
50 INPUT "Overwrite (Y/N) "; A$
60 A$=LEFT$(A$,1)
70 IF A$="Y" OR A$="y" THEN GOTO 110
80 IF A$="N" OR A$="n" THEN GOTO 210
90 PRINT "Please answer Y or N."
100 GOTO 50
110 OSCLI "SETEVAL NONO_OVERWRITE 1"
120 *BYE
210 OSCLI "SETEVAL NONO_OVERWRITE 0"
220 *BYE
