; Made by tools/make_optional_bibles.py from bibles/optional/catalog.json. Do not edit.

SectionGroup "$(SecMoreBibles)" SecMoreBibles
  Section /o "English: American Standard Version (1901)" SecBible_ASV
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\ASV.json"
  SectionEnd
  Section /o "English: Berean Standard Bible" SecBible_BSB
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\BSB.json"
  SectionEnd
  Section /o "English: Bible in Basic English (1965)" SecBible_BBE
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\BBE.json"
  SectionEnd
  Section /o "English: Darby Translation (1890)" SecBible_DARBY
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\DARBY.json"
  SectionEnd
  Section /o "English: Douay-Rheims American (1899)" SecBible_DRA
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\DRA.json"
  SectionEnd
  Section /o "English: Free Bible Version" SecBible_FBV
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\FBV.json"
  SectionEnd
  Section /o "English: Geneva Bible (1599)" SecBible_GNV
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\GNV.json"
  SectionEnd
  Section /o "English: Literal Standard Version" SecBible_LSV
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\LSV.json"
  SectionEnd
  Section /o "English: Revised Version (1885)" SecBible_RV1885
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\RV1885.json"
  SectionEnd
  Section /o "English: Young's Literal Translation (1898)" SecBible_YLT
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\YLT.json"
  SectionEnd
  Section /o "Czech: Bible kralická (1613)" SecBible_BKR
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\BKR.json"
  SectionEnd
  Section /o "Esperanto: La Sankta Biblio (1926)" SecBible_ESP1926
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\ESP1926.json"
  SectionEnd
  Section /o "Finnish: Pyhä Raamattu (1933/1938)" SecBible_FI1938
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\FI1938.json"
  SectionEnd
  Section /o "Hungarian: Károli Biblia (1908)" SecBible_KAROLI
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\KAROLI.json"
  SectionEnd
  Section /o "Latin: Biblia Sacra Vulgata (Clementina)" SecBible_VULG
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\VULG.json"
  SectionEnd
  Section /o "Portuguese: Tradução Brasileira (1917)" SecBible_TB1917
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\TB1917.json"
  SectionEnd
  Section /o "Serbian: Даничић-Караџић (Serbian, 1865)" SecBible_SRDK
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\SRDK.json"
  SectionEnd
  Section /o "Spanish: Reina-Valera Antigua (1909)" SecBible_RVA
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\RVA.json"
  SectionEnd
  Section /o "Tagalog: Ang Biblia (1905)" SecBible_ABTAG
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\ABTAG.json"
  SectionEnd
  Section /o "Vietnamese: Kinh Thánh Tiếng Việt (1925)" SecBible_VIE1925
    SetOutPath "$INSTDIR\bibles"
    File "${SRC}\bibles\optional\VIE1925.json"
  SectionEnd
SectionGroupEnd

!macro OptionalBiblesInit
  IfFileExists "$INSTDIR\bibles\ASV.json" 0 +2
    SectionSetFlags ${SecBible_ASV} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\BSB.json" 0 +2
    SectionSetFlags ${SecBible_BSB} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\BBE.json" 0 +2
    SectionSetFlags ${SecBible_BBE} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\DARBY.json" 0 +2
    SectionSetFlags ${SecBible_DARBY} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\DRA.json" 0 +2
    SectionSetFlags ${SecBible_DRA} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\FBV.json" 0 +2
    SectionSetFlags ${SecBible_FBV} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\GNV.json" 0 +2
    SectionSetFlags ${SecBible_GNV} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\LSV.json" 0 +2
    SectionSetFlags ${SecBible_LSV} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\RV1885.json" 0 +2
    SectionSetFlags ${SecBible_RV1885} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\YLT.json" 0 +2
    SectionSetFlags ${SecBible_YLT} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\BKR.json" 0 +2
    SectionSetFlags ${SecBible_BKR} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\ESP1926.json" 0 +2
    SectionSetFlags ${SecBible_ESP1926} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\FI1938.json" 0 +2
    SectionSetFlags ${SecBible_FI1938} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\KAROLI.json" 0 +2
    SectionSetFlags ${SecBible_KAROLI} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\VULG.json" 0 +2
    SectionSetFlags ${SecBible_VULG} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\TB1917.json" 0 +2
    SectionSetFlags ${SecBible_TB1917} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\SRDK.json" 0 +2
    SectionSetFlags ${SecBible_SRDK} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\RVA.json" 0 +2
    SectionSetFlags ${SecBible_RVA} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\ABTAG.json" 0 +2
    SectionSetFlags ${SecBible_ABTAG} ${SF_SELECTED}
  IfFileExists "$INSTDIR\bibles\VIE1925.json" 0 +2
    SectionSetFlags ${SecBible_VIE1925} ${SF_SELECTED}
!macroend

!macro OptionalBiblesDone
  SectionGetFlags ${SecBible_ASV} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\ASV.json"
  SectionGetFlags ${SecBible_BSB} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\BSB.json"
  SectionGetFlags ${SecBible_BBE} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\BBE.json"
  SectionGetFlags ${SecBible_DARBY} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\DARBY.json"
  SectionGetFlags ${SecBible_DRA} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\DRA.json"
  SectionGetFlags ${SecBible_FBV} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\FBV.json"
  SectionGetFlags ${SecBible_GNV} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\GNV.json"
  SectionGetFlags ${SecBible_LSV} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\LSV.json"
  SectionGetFlags ${SecBible_RV1885} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\RV1885.json"
  SectionGetFlags ${SecBible_YLT} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\YLT.json"
  SectionGetFlags ${SecBible_BKR} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\BKR.json"
  SectionGetFlags ${SecBible_ESP1926} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\ESP1926.json"
  SectionGetFlags ${SecBible_FI1938} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\FI1938.json"
  SectionGetFlags ${SecBible_KAROLI} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\KAROLI.json"
  SectionGetFlags ${SecBible_VULG} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\VULG.json"
  SectionGetFlags ${SecBible_TB1917} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\TB1917.json"
  SectionGetFlags ${SecBible_SRDK} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\SRDK.json"
  SectionGetFlags ${SecBible_RVA} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\RVA.json"
  SectionGetFlags ${SecBible_ABTAG} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\ABTAG.json"
  SectionGetFlags ${SecBible_VIE1925} $0
  IntOp $0 $0 & ${SF_SELECTED}
  StrCmp $0 ${SF_SELECTED} +2 0
    Delete "$INSTDIR\bibles\VIE1925.json"
!macroend

!macro OptionalBiblesDescriptions
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMoreBibles} $(SecMoreBiblesDesc)
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_ASV} "American Standard Version (1901). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_BSB} "Berean Standard Bible. Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_BBE} "Bible in Basic English (1965). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_DARBY} "Darby Translation (1890). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_DRA} "Douay-Rheims American (1899). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_FBV} "Free Bible Version, © Dr. Jonathan Gallagher. CC BY-SA 4.0."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_GNV} "Geneva Bible (1599). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_LSV} "Literal Standard Version, © Covenant Press. CC BY-SA 4.0."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_RV1885} "Revised Version (1885). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_YLT} "Young's Literal Translation (1898). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_BKR} "Bible kralická (1613). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_ESP1926} "La Sankta Biblio (1926). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_FI1938} "Pyhä Raamattu (1933/1938). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_KAROLI} "Károli Biblia (1908). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_VULG} "Biblia Sacra Vulgata (Clementina). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_TB1917} "Tradução Brasileira (1917). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_SRDK} "Даничић-Караџић (Serbian, 1865). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_RVA} "Reina-Valera Antigua (1909). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_ABTAG} "Ang Biblia (1905). Public domain."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecBible_VIE1925} "Kinh Thánh Tiếng Việt (1925). Public domain."
!macroend
