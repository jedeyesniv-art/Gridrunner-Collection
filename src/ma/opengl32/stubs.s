# Forwarding stubs: each export jumps to the real opengl32.dll function (g_real[i], filled in DllMain).
.text
.globl stub_GlmfBeginGlsBlock
stub_GlmfBeginGlsBlock:
  jmpq *g_real+0(%rip)
.globl stub_GlmfCloseMetaFile
stub_GlmfCloseMetaFile:
  jmpq *g_real+8(%rip)
.globl stub_GlmfEndGlsBlock
stub_GlmfEndGlsBlock:
  jmpq *g_real+16(%rip)
.globl stub_GlmfEndPlayback
stub_GlmfEndPlayback:
  jmpq *g_real+24(%rip)
.globl stub_GlmfInitPlayback
stub_GlmfInitPlayback:
  jmpq *g_real+32(%rip)
.globl stub_GlmfPlayGlsRecord
stub_GlmfPlayGlsRecord:
  jmpq *g_real+40(%rip)
.globl stub_glAccum
stub_glAccum:
  jmpq *g_real+48(%rip)
.globl stub_glAlphaFunc
stub_glAlphaFunc:
  jmpq *g_real+56(%rip)
.globl stub_glAreTexturesResident
stub_glAreTexturesResident:
  jmpq *g_real+64(%rip)
.globl stub_glArrayElement
stub_glArrayElement:
  jmpq *g_real+72(%rip)
.globl stub_glBegin
stub_glBegin:
  jmpq *g_real+80(%rip)
.globl stub_glBindTexture
stub_glBindTexture:
  jmpq *g_real+88(%rip)
.globl stub_glBitmap
stub_glBitmap:
  jmpq *g_real+96(%rip)
.globl stub_glBlendFunc
stub_glBlendFunc:
  jmpq *g_real+104(%rip)
.globl stub_glCallList
stub_glCallList:
  jmpq *g_real+112(%rip)
.globl stub_glCallLists
stub_glCallLists:
  jmpq *g_real+120(%rip)
.globl stub_glClear
stub_glClear:
  jmpq *g_real+128(%rip)
.globl stub_glClearAccum
stub_glClearAccum:
  jmpq *g_real+136(%rip)
.globl stub_glClearColor
stub_glClearColor:
  jmpq *g_real+144(%rip)
.globl stub_glClearDepth
stub_glClearDepth:
  jmpq *g_real+152(%rip)
.globl stub_glClearIndex
stub_glClearIndex:
  jmpq *g_real+160(%rip)
.globl stub_glClearStencil
stub_glClearStencil:
  jmpq *g_real+168(%rip)
.globl stub_glClipPlane
stub_glClipPlane:
  jmpq *g_real+176(%rip)
.globl stub_glColor3b
stub_glColor3b:
  jmpq *g_real+184(%rip)
.globl stub_glColor3bv
stub_glColor3bv:
  jmpq *g_real+192(%rip)
.globl stub_glColor3d
stub_glColor3d:
  jmpq *g_real+200(%rip)
.globl stub_glColor3dv
stub_glColor3dv:
  jmpq *g_real+208(%rip)
.globl stub_glColor3f
stub_glColor3f:
  jmpq *g_real+216(%rip)
.globl stub_glColor3fv
stub_glColor3fv:
  jmpq *g_real+224(%rip)
.globl stub_glColor3i
stub_glColor3i:
  jmpq *g_real+232(%rip)
.globl stub_glColor3iv
stub_glColor3iv:
  jmpq *g_real+240(%rip)
.globl stub_glColor3s
stub_glColor3s:
  jmpq *g_real+248(%rip)
.globl stub_glColor3sv
stub_glColor3sv:
  jmpq *g_real+256(%rip)
.globl stub_glColor3ub
stub_glColor3ub:
  jmpq *g_real+264(%rip)
.globl stub_glColor3ubv
stub_glColor3ubv:
  jmpq *g_real+272(%rip)
.globl stub_glColor3ui
stub_glColor3ui:
  jmpq *g_real+280(%rip)
.globl stub_glColor3uiv
stub_glColor3uiv:
  jmpq *g_real+288(%rip)
.globl stub_glColor3us
stub_glColor3us:
  jmpq *g_real+296(%rip)
.globl stub_glColor3usv
stub_glColor3usv:
  jmpq *g_real+304(%rip)
.globl stub_glColor4b
stub_glColor4b:
  jmpq *g_real+312(%rip)
.globl stub_glColor4bv
stub_glColor4bv:
  jmpq *g_real+320(%rip)
.globl stub_glColor4d
stub_glColor4d:
  jmpq *g_real+328(%rip)
.globl stub_glColor4dv
stub_glColor4dv:
  jmpq *g_real+336(%rip)
.globl stub_glColor4f
stub_glColor4f:
  jmpq *g_real+344(%rip)
.globl stub_glColor4fv
stub_glColor4fv:
  jmpq *g_real+352(%rip)
.globl stub_glColor4i
stub_glColor4i:
  jmpq *g_real+360(%rip)
.globl stub_glColor4iv
stub_glColor4iv:
  jmpq *g_real+368(%rip)
.globl stub_glColor4s
stub_glColor4s:
  jmpq *g_real+376(%rip)
.globl stub_glColor4sv
stub_glColor4sv:
  jmpq *g_real+384(%rip)
.globl stub_glColor4ub
stub_glColor4ub:
  jmpq *g_real+392(%rip)
.globl stub_glColor4ubv
stub_glColor4ubv:
  jmpq *g_real+400(%rip)
.globl stub_glColor4ui
stub_glColor4ui:
  jmpq *g_real+408(%rip)
.globl stub_glColor4uiv
stub_glColor4uiv:
  jmpq *g_real+416(%rip)
.globl stub_glColor4us
stub_glColor4us:
  jmpq *g_real+424(%rip)
.globl stub_glColor4usv
stub_glColor4usv:
  jmpq *g_real+432(%rip)
.globl stub_glColorMask
stub_glColorMask:
  jmpq *g_real+440(%rip)
.globl stub_glColorMaterial
stub_glColorMaterial:
  jmpq *g_real+448(%rip)
.globl stub_glColorPointer
stub_glColorPointer:
  jmpq *g_real+456(%rip)
.globl stub_glCopyPixels
stub_glCopyPixels:
  jmpq *g_real+464(%rip)
.globl stub_glCopyTexImage1D
stub_glCopyTexImage1D:
  jmpq *g_real+472(%rip)
.globl stub_glCopyTexImage2D
stub_glCopyTexImage2D:
  jmpq *g_real+480(%rip)
.globl stub_glCopyTexSubImage1D
stub_glCopyTexSubImage1D:
  jmpq *g_real+488(%rip)
.globl stub_glCopyTexSubImage2D
stub_glCopyTexSubImage2D:
  jmpq *g_real+496(%rip)
.globl stub_glCullFace
stub_glCullFace:
  jmpq *g_real+504(%rip)
.globl stub_glDebugEntry
stub_glDebugEntry:
  jmpq *g_real+512(%rip)
.globl stub_glDeleteLists
stub_glDeleteLists:
  jmpq *g_real+520(%rip)
.globl stub_glDeleteTextures
stub_glDeleteTextures:
  jmpq *g_real+528(%rip)
.globl stub_glDepthFunc
stub_glDepthFunc:
  jmpq *g_real+536(%rip)
.globl stub_glDepthMask
stub_glDepthMask:
  jmpq *g_real+544(%rip)
.globl stub_glDepthRange
stub_glDepthRange:
  jmpq *g_real+552(%rip)
.globl stub_glDisable
stub_glDisable:
  jmpq *g_real+560(%rip)
.globl stub_glDisableClientState
stub_glDisableClientState:
  jmpq *g_real+568(%rip)
.globl stub_glDrawArrays
stub_glDrawArrays:
  jmpq *g_real+576(%rip)
.globl stub_glDrawBuffer
stub_glDrawBuffer:
  jmpq *g_real+584(%rip)
.globl stub_glDrawElements
stub_glDrawElements:
  jmpq *g_real+592(%rip)
.globl stub_glDrawPixels
stub_glDrawPixels:
  jmpq *g_real+600(%rip)
.globl stub_glEdgeFlag
stub_glEdgeFlag:
  jmpq *g_real+608(%rip)
.globl stub_glEdgeFlagPointer
stub_glEdgeFlagPointer:
  jmpq *g_real+616(%rip)
.globl stub_glEdgeFlagv
stub_glEdgeFlagv:
  jmpq *g_real+624(%rip)
.globl stub_glEnable
stub_glEnable:
  jmpq *g_real+632(%rip)
.globl stub_glEnableClientState
stub_glEnableClientState:
  jmpq *g_real+640(%rip)
.globl stub_glEnd
stub_glEnd:
  jmpq *g_real+648(%rip)
.globl stub_glEndList
stub_glEndList:
  jmpq *g_real+656(%rip)
.globl stub_glEvalCoord1d
stub_glEvalCoord1d:
  jmpq *g_real+664(%rip)
.globl stub_glEvalCoord1dv
stub_glEvalCoord1dv:
  jmpq *g_real+672(%rip)
.globl stub_glEvalCoord1f
stub_glEvalCoord1f:
  jmpq *g_real+680(%rip)
.globl stub_glEvalCoord1fv
stub_glEvalCoord1fv:
  jmpq *g_real+688(%rip)
.globl stub_glEvalCoord2d
stub_glEvalCoord2d:
  jmpq *g_real+696(%rip)
.globl stub_glEvalCoord2dv
stub_glEvalCoord2dv:
  jmpq *g_real+704(%rip)
.globl stub_glEvalCoord2f
stub_glEvalCoord2f:
  jmpq *g_real+712(%rip)
.globl stub_glEvalCoord2fv
stub_glEvalCoord2fv:
  jmpq *g_real+720(%rip)
.globl stub_glEvalMesh1
stub_glEvalMesh1:
  jmpq *g_real+728(%rip)
.globl stub_glEvalMesh2
stub_glEvalMesh2:
  jmpq *g_real+736(%rip)
.globl stub_glEvalPoint1
stub_glEvalPoint1:
  jmpq *g_real+744(%rip)
.globl stub_glEvalPoint2
stub_glEvalPoint2:
  jmpq *g_real+752(%rip)
.globl stub_glFeedbackBuffer
stub_glFeedbackBuffer:
  jmpq *g_real+760(%rip)
.globl stub_glFinish
stub_glFinish:
  jmpq *g_real+768(%rip)
.globl stub_glFlush
stub_glFlush:
  jmpq *g_real+776(%rip)
.globl stub_glFogf
stub_glFogf:
  jmpq *g_real+784(%rip)
.globl stub_glFogfv
stub_glFogfv:
  jmpq *g_real+792(%rip)
.globl stub_glFogi
stub_glFogi:
  jmpq *g_real+800(%rip)
.globl stub_glFogiv
stub_glFogiv:
  jmpq *g_real+808(%rip)
.globl stub_glFrontFace
stub_glFrontFace:
  jmpq *g_real+816(%rip)
.globl stub_glFrustum
stub_glFrustum:
  jmpq *g_real+824(%rip)
.globl stub_glGenLists
stub_glGenLists:
  jmpq *g_real+832(%rip)
.globl stub_glGenTextures
stub_glGenTextures:
  jmpq *g_real+840(%rip)
.globl stub_glGetBooleanv
stub_glGetBooleanv:
  jmpq *g_real+848(%rip)
.globl stub_glGetClipPlane
stub_glGetClipPlane:
  jmpq *g_real+856(%rip)
.globl stub_glGetDoublev
stub_glGetDoublev:
  jmpq *g_real+864(%rip)
.globl stub_glGetError
stub_glGetError:
  jmpq *g_real+872(%rip)
.globl stub_glGetFloatv
stub_glGetFloatv:
  jmpq *g_real+880(%rip)
.globl stub_glGetIntegerv
stub_glGetIntegerv:
  jmpq *g_real+888(%rip)
.globl stub_glGetLightfv
stub_glGetLightfv:
  jmpq *g_real+896(%rip)
.globl stub_glGetLightiv
stub_glGetLightiv:
  jmpq *g_real+904(%rip)
.globl stub_glGetMapdv
stub_glGetMapdv:
  jmpq *g_real+912(%rip)
.globl stub_glGetMapfv
stub_glGetMapfv:
  jmpq *g_real+920(%rip)
.globl stub_glGetMapiv
stub_glGetMapiv:
  jmpq *g_real+928(%rip)
.globl stub_glGetMaterialfv
stub_glGetMaterialfv:
  jmpq *g_real+936(%rip)
.globl stub_glGetMaterialiv
stub_glGetMaterialiv:
  jmpq *g_real+944(%rip)
.globl stub_glGetPixelMapfv
stub_glGetPixelMapfv:
  jmpq *g_real+952(%rip)
.globl stub_glGetPixelMapuiv
stub_glGetPixelMapuiv:
  jmpq *g_real+960(%rip)
.globl stub_glGetPixelMapusv
stub_glGetPixelMapusv:
  jmpq *g_real+968(%rip)
.globl stub_glGetPointerv
stub_glGetPointerv:
  jmpq *g_real+976(%rip)
.globl stub_glGetPolygonStipple
stub_glGetPolygonStipple:
  jmpq *g_real+984(%rip)
.globl stub_glGetString
stub_glGetString:
  jmpq *g_real+992(%rip)
.globl stub_glGetTexEnvfv
stub_glGetTexEnvfv:
  jmpq *g_real+1000(%rip)
.globl stub_glGetTexEnviv
stub_glGetTexEnviv:
  jmpq *g_real+1008(%rip)
.globl stub_glGetTexGendv
stub_glGetTexGendv:
  jmpq *g_real+1016(%rip)
.globl stub_glGetTexGenfv
stub_glGetTexGenfv:
  jmpq *g_real+1024(%rip)
.globl stub_glGetTexGeniv
stub_glGetTexGeniv:
  jmpq *g_real+1032(%rip)
.globl stub_glGetTexImage
stub_glGetTexImage:
  jmpq *g_real+1040(%rip)
.globl stub_glGetTexLevelParameterfv
stub_glGetTexLevelParameterfv:
  jmpq *g_real+1048(%rip)
.globl stub_glGetTexLevelParameteriv
stub_glGetTexLevelParameteriv:
  jmpq *g_real+1056(%rip)
.globl stub_glGetTexParameterfv
stub_glGetTexParameterfv:
  jmpq *g_real+1064(%rip)
.globl stub_glGetTexParameteriv
stub_glGetTexParameteriv:
  jmpq *g_real+1072(%rip)
.globl stub_glHint
stub_glHint:
  jmpq *g_real+1080(%rip)
.globl stub_glIndexMask
stub_glIndexMask:
  jmpq *g_real+1088(%rip)
.globl stub_glIndexPointer
stub_glIndexPointer:
  jmpq *g_real+1096(%rip)
.globl stub_glIndexd
stub_glIndexd:
  jmpq *g_real+1104(%rip)
.globl stub_glIndexdv
stub_glIndexdv:
  jmpq *g_real+1112(%rip)
.globl stub_glIndexf
stub_glIndexf:
  jmpq *g_real+1120(%rip)
.globl stub_glIndexfv
stub_glIndexfv:
  jmpq *g_real+1128(%rip)
.globl stub_glIndexi
stub_glIndexi:
  jmpq *g_real+1136(%rip)
.globl stub_glIndexiv
stub_glIndexiv:
  jmpq *g_real+1144(%rip)
.globl stub_glIndexs
stub_glIndexs:
  jmpq *g_real+1152(%rip)
.globl stub_glIndexsv
stub_glIndexsv:
  jmpq *g_real+1160(%rip)
.globl stub_glIndexub
stub_glIndexub:
  jmpq *g_real+1168(%rip)
.globl stub_glIndexubv
stub_glIndexubv:
  jmpq *g_real+1176(%rip)
.globl stub_glInitNames
stub_glInitNames:
  jmpq *g_real+1184(%rip)
.globl stub_glInterleavedArrays
stub_glInterleavedArrays:
  jmpq *g_real+1192(%rip)
.globl stub_glIsEnabled
stub_glIsEnabled:
  jmpq *g_real+1200(%rip)
.globl stub_glIsList
stub_glIsList:
  jmpq *g_real+1208(%rip)
.globl stub_glIsTexture
stub_glIsTexture:
  jmpq *g_real+1216(%rip)
.globl stub_glLightModelf
stub_glLightModelf:
  jmpq *g_real+1224(%rip)
.globl stub_glLightModelfv
stub_glLightModelfv:
  jmpq *g_real+1232(%rip)
.globl stub_glLightModeli
stub_glLightModeli:
  jmpq *g_real+1240(%rip)
.globl stub_glLightModeliv
stub_glLightModeliv:
  jmpq *g_real+1248(%rip)
.globl stub_glLightf
stub_glLightf:
  jmpq *g_real+1256(%rip)
.globl stub_glLightfv
stub_glLightfv:
  jmpq *g_real+1264(%rip)
.globl stub_glLighti
stub_glLighti:
  jmpq *g_real+1272(%rip)
.globl stub_glLightiv
stub_glLightiv:
  jmpq *g_real+1280(%rip)
.globl stub_glLineStipple
stub_glLineStipple:
  jmpq *g_real+1288(%rip)
.globl stub_glLineWidth
stub_glLineWidth:
  jmpq *g_real+1296(%rip)
.globl stub_glListBase
stub_glListBase:
  jmpq *g_real+1304(%rip)
.globl stub_glLoadIdentity
stub_glLoadIdentity:
  jmpq *g_real+1312(%rip)
.globl stub_glLoadMatrixd
stub_glLoadMatrixd:
  jmpq *g_real+1320(%rip)
.globl stub_glLoadMatrixf
stub_glLoadMatrixf:
  jmpq *g_real+1328(%rip)
.globl stub_glLoadName
stub_glLoadName:
  jmpq *g_real+1336(%rip)
.globl stub_glLogicOp
stub_glLogicOp:
  jmpq *g_real+1344(%rip)
.globl stub_glMap1d
stub_glMap1d:
  jmpq *g_real+1352(%rip)
.globl stub_glMap1f
stub_glMap1f:
  jmpq *g_real+1360(%rip)
.globl stub_glMap2d
stub_glMap2d:
  jmpq *g_real+1368(%rip)
.globl stub_glMap2f
stub_glMap2f:
  jmpq *g_real+1376(%rip)
.globl stub_glMapGrid1d
stub_glMapGrid1d:
  jmpq *g_real+1384(%rip)
.globl stub_glMapGrid1f
stub_glMapGrid1f:
  jmpq *g_real+1392(%rip)
.globl stub_glMapGrid2d
stub_glMapGrid2d:
  jmpq *g_real+1400(%rip)
.globl stub_glMapGrid2f
stub_glMapGrid2f:
  jmpq *g_real+1408(%rip)
.globl stub_glMaterialf
stub_glMaterialf:
  jmpq *g_real+1416(%rip)
.globl stub_glMaterialfv
stub_glMaterialfv:
  jmpq *g_real+1424(%rip)
.globl stub_glMateriali
stub_glMateriali:
  jmpq *g_real+1432(%rip)
.globl stub_glMaterialiv
stub_glMaterialiv:
  jmpq *g_real+1440(%rip)
.globl stub_glMatrixMode
stub_glMatrixMode:
  jmpq *g_real+1448(%rip)
.globl stub_glMultMatrixd
stub_glMultMatrixd:
  jmpq *g_real+1456(%rip)
.globl stub_glMultMatrixf
stub_glMultMatrixf:
  jmpq *g_real+1464(%rip)
.globl stub_glNewList
stub_glNewList:
  jmpq *g_real+1472(%rip)
.globl stub_glNormal3b
stub_glNormal3b:
  jmpq *g_real+1480(%rip)
.globl stub_glNormal3bv
stub_glNormal3bv:
  jmpq *g_real+1488(%rip)
.globl stub_glNormal3d
stub_glNormal3d:
  jmpq *g_real+1496(%rip)
.globl stub_glNormal3dv
stub_glNormal3dv:
  jmpq *g_real+1504(%rip)
.globl stub_glNormal3f
stub_glNormal3f:
  jmpq *g_real+1512(%rip)
.globl stub_glNormal3fv
stub_glNormal3fv:
  jmpq *g_real+1520(%rip)
.globl stub_glNormal3i
stub_glNormal3i:
  jmpq *g_real+1528(%rip)
.globl stub_glNormal3iv
stub_glNormal3iv:
  jmpq *g_real+1536(%rip)
.globl stub_glNormal3s
stub_glNormal3s:
  jmpq *g_real+1544(%rip)
.globl stub_glNormal3sv
stub_glNormal3sv:
  jmpq *g_real+1552(%rip)
.globl stub_glNormalPointer
stub_glNormalPointer:
  jmpq *g_real+1560(%rip)
.globl stub_glOrtho
stub_glOrtho:
  jmpq *g_real+1568(%rip)
.globl stub_glPassThrough
stub_glPassThrough:
  jmpq *g_real+1576(%rip)
.globl stub_glPixelMapfv
stub_glPixelMapfv:
  jmpq *g_real+1584(%rip)
.globl stub_glPixelMapuiv
stub_glPixelMapuiv:
  jmpq *g_real+1592(%rip)
.globl stub_glPixelMapusv
stub_glPixelMapusv:
  jmpq *g_real+1600(%rip)
.globl stub_glPixelStoref
stub_glPixelStoref:
  jmpq *g_real+1608(%rip)
.globl stub_glPixelStorei
stub_glPixelStorei:
  jmpq *g_real+1616(%rip)
.globl stub_glPixelTransferf
stub_glPixelTransferf:
  jmpq *g_real+1624(%rip)
.globl stub_glPixelTransferi
stub_glPixelTransferi:
  jmpq *g_real+1632(%rip)
.globl stub_glPixelZoom
stub_glPixelZoom:
  jmpq *g_real+1640(%rip)
.globl stub_glPointSize
stub_glPointSize:
  jmpq *g_real+1648(%rip)
.globl stub_glPolygonMode
stub_glPolygonMode:
  jmpq *g_real+1656(%rip)
.globl stub_glPolygonOffset
stub_glPolygonOffset:
  jmpq *g_real+1664(%rip)
.globl stub_glPolygonStipple
stub_glPolygonStipple:
  jmpq *g_real+1672(%rip)
.globl stub_glPopAttrib
stub_glPopAttrib:
  jmpq *g_real+1680(%rip)
.globl stub_glPopClientAttrib
stub_glPopClientAttrib:
  jmpq *g_real+1688(%rip)
.globl stub_glPopMatrix
stub_glPopMatrix:
  jmpq *g_real+1696(%rip)
.globl stub_glPopName
stub_glPopName:
  jmpq *g_real+1704(%rip)
.globl stub_glPrioritizeTextures
stub_glPrioritizeTextures:
  jmpq *g_real+1712(%rip)
.globl stub_glPushAttrib
stub_glPushAttrib:
  jmpq *g_real+1720(%rip)
.globl stub_glPushClientAttrib
stub_glPushClientAttrib:
  jmpq *g_real+1728(%rip)
.globl stub_glPushMatrix
stub_glPushMatrix:
  jmpq *g_real+1736(%rip)
.globl stub_glPushName
stub_glPushName:
  jmpq *g_real+1744(%rip)
.globl stub_glRasterPos2d
stub_glRasterPos2d:
  jmpq *g_real+1752(%rip)
.globl stub_glRasterPos2dv
stub_glRasterPos2dv:
  jmpq *g_real+1760(%rip)
.globl stub_glRasterPos2f
stub_glRasterPos2f:
  jmpq *g_real+1768(%rip)
.globl stub_glRasterPos2fv
stub_glRasterPos2fv:
  jmpq *g_real+1776(%rip)
.globl stub_glRasterPos2i
stub_glRasterPos2i:
  jmpq *g_real+1784(%rip)
.globl stub_glRasterPos2iv
stub_glRasterPos2iv:
  jmpq *g_real+1792(%rip)
.globl stub_glRasterPos2s
stub_glRasterPos2s:
  jmpq *g_real+1800(%rip)
.globl stub_glRasterPos2sv
stub_glRasterPos2sv:
  jmpq *g_real+1808(%rip)
.globl stub_glRasterPos3d
stub_glRasterPos3d:
  jmpq *g_real+1816(%rip)
.globl stub_glRasterPos3dv
stub_glRasterPos3dv:
  jmpq *g_real+1824(%rip)
.globl stub_glRasterPos3f
stub_glRasterPos3f:
  jmpq *g_real+1832(%rip)
.globl stub_glRasterPos3fv
stub_glRasterPos3fv:
  jmpq *g_real+1840(%rip)
.globl stub_glRasterPos3i
stub_glRasterPos3i:
  jmpq *g_real+1848(%rip)
.globl stub_glRasterPos3iv
stub_glRasterPos3iv:
  jmpq *g_real+1856(%rip)
.globl stub_glRasterPos3s
stub_glRasterPos3s:
  jmpq *g_real+1864(%rip)
.globl stub_glRasterPos3sv
stub_glRasterPos3sv:
  jmpq *g_real+1872(%rip)
.globl stub_glRasterPos4d
stub_glRasterPos4d:
  jmpq *g_real+1880(%rip)
.globl stub_glRasterPos4dv
stub_glRasterPos4dv:
  jmpq *g_real+1888(%rip)
.globl stub_glRasterPos4f
stub_glRasterPos4f:
  jmpq *g_real+1896(%rip)
.globl stub_glRasterPos4fv
stub_glRasterPos4fv:
  jmpq *g_real+1904(%rip)
.globl stub_glRasterPos4i
stub_glRasterPos4i:
  jmpq *g_real+1912(%rip)
.globl stub_glRasterPos4iv
stub_glRasterPos4iv:
  jmpq *g_real+1920(%rip)
.globl stub_glRasterPos4s
stub_glRasterPos4s:
  jmpq *g_real+1928(%rip)
.globl stub_glRasterPos4sv
stub_glRasterPos4sv:
  jmpq *g_real+1936(%rip)
.globl stub_glReadBuffer
stub_glReadBuffer:
  jmpq *g_real+1944(%rip)
.globl stub_glReadPixels
stub_glReadPixels:
  jmpq *g_real+1952(%rip)
.globl stub_glRectd
stub_glRectd:
  jmpq *g_real+1960(%rip)
.globl stub_glRectdv
stub_glRectdv:
  jmpq *g_real+1968(%rip)
.globl stub_glRectf
stub_glRectf:
  jmpq *g_real+1976(%rip)
.globl stub_glRectfv
stub_glRectfv:
  jmpq *g_real+1984(%rip)
.globl stub_glRecti
stub_glRecti:
  jmpq *g_real+1992(%rip)
.globl stub_glRectiv
stub_glRectiv:
  jmpq *g_real+2000(%rip)
.globl stub_glRects
stub_glRects:
  jmpq *g_real+2008(%rip)
.globl stub_glRectsv
stub_glRectsv:
  jmpq *g_real+2016(%rip)
.globl stub_glRenderMode
stub_glRenderMode:
  jmpq *g_real+2024(%rip)
.globl stub_glRotated
stub_glRotated:
  jmpq *g_real+2032(%rip)
.globl stub_glRotatef
stub_glRotatef:
  jmpq *g_real+2040(%rip)
.globl stub_glScaled
stub_glScaled:
  jmpq *g_real+2048(%rip)
.globl stub_glScalef
stub_glScalef:
  jmpq *g_real+2056(%rip)
.globl stub_glScissor
stub_glScissor:
  jmpq *g_real+2064(%rip)
.globl stub_glSelectBuffer
stub_glSelectBuffer:
  jmpq *g_real+2072(%rip)
.globl stub_glShadeModel
stub_glShadeModel:
  jmpq *g_real+2080(%rip)
.globl stub_glStencilFunc
stub_glStencilFunc:
  jmpq *g_real+2088(%rip)
.globl stub_glStencilMask
stub_glStencilMask:
  jmpq *g_real+2096(%rip)
.globl stub_glStencilOp
stub_glStencilOp:
  jmpq *g_real+2104(%rip)
.globl stub_glTexCoord1d
stub_glTexCoord1d:
  jmpq *g_real+2112(%rip)
.globl stub_glTexCoord1dv
stub_glTexCoord1dv:
  jmpq *g_real+2120(%rip)
.globl stub_glTexCoord1f
stub_glTexCoord1f:
  jmpq *g_real+2128(%rip)
.globl stub_glTexCoord1fv
stub_glTexCoord1fv:
  jmpq *g_real+2136(%rip)
.globl stub_glTexCoord1i
stub_glTexCoord1i:
  jmpq *g_real+2144(%rip)
.globl stub_glTexCoord1iv
stub_glTexCoord1iv:
  jmpq *g_real+2152(%rip)
.globl stub_glTexCoord1s
stub_glTexCoord1s:
  jmpq *g_real+2160(%rip)
.globl stub_glTexCoord1sv
stub_glTexCoord1sv:
  jmpq *g_real+2168(%rip)
.globl stub_glTexCoord2d
stub_glTexCoord2d:
  jmpq *g_real+2176(%rip)
.globl stub_glTexCoord2dv
stub_glTexCoord2dv:
  jmpq *g_real+2184(%rip)
.globl stub_glTexCoord2f
stub_glTexCoord2f:
  jmpq *g_real+2192(%rip)
.globl stub_glTexCoord2fv
stub_glTexCoord2fv:
  jmpq *g_real+2200(%rip)
.globl stub_glTexCoord2i
stub_glTexCoord2i:
  jmpq *g_real+2208(%rip)
.globl stub_glTexCoord2iv
stub_glTexCoord2iv:
  jmpq *g_real+2216(%rip)
.globl stub_glTexCoord2s
stub_glTexCoord2s:
  jmpq *g_real+2224(%rip)
.globl stub_glTexCoord2sv
stub_glTexCoord2sv:
  jmpq *g_real+2232(%rip)
.globl stub_glTexCoord3d
stub_glTexCoord3d:
  jmpq *g_real+2240(%rip)
.globl stub_glTexCoord3dv
stub_glTexCoord3dv:
  jmpq *g_real+2248(%rip)
.globl stub_glTexCoord3f
stub_glTexCoord3f:
  jmpq *g_real+2256(%rip)
.globl stub_glTexCoord3fv
stub_glTexCoord3fv:
  jmpq *g_real+2264(%rip)
.globl stub_glTexCoord3i
stub_glTexCoord3i:
  jmpq *g_real+2272(%rip)
.globl stub_glTexCoord3iv
stub_glTexCoord3iv:
  jmpq *g_real+2280(%rip)
.globl stub_glTexCoord3s
stub_glTexCoord3s:
  jmpq *g_real+2288(%rip)
.globl stub_glTexCoord3sv
stub_glTexCoord3sv:
  jmpq *g_real+2296(%rip)
.globl stub_glTexCoord4d
stub_glTexCoord4d:
  jmpq *g_real+2304(%rip)
.globl stub_glTexCoord4dv
stub_glTexCoord4dv:
  jmpq *g_real+2312(%rip)
.globl stub_glTexCoord4f
stub_glTexCoord4f:
  jmpq *g_real+2320(%rip)
.globl stub_glTexCoord4fv
stub_glTexCoord4fv:
  jmpq *g_real+2328(%rip)
.globl stub_glTexCoord4i
stub_glTexCoord4i:
  jmpq *g_real+2336(%rip)
.globl stub_glTexCoord4iv
stub_glTexCoord4iv:
  jmpq *g_real+2344(%rip)
.globl stub_glTexCoord4s
stub_glTexCoord4s:
  jmpq *g_real+2352(%rip)
.globl stub_glTexCoord4sv
stub_glTexCoord4sv:
  jmpq *g_real+2360(%rip)
.globl stub_glTexCoordPointer
stub_glTexCoordPointer:
  jmpq *g_real+2368(%rip)
.globl stub_glTexEnvf
stub_glTexEnvf:
  jmpq *g_real+2376(%rip)
.globl stub_glTexEnvfv
stub_glTexEnvfv:
  jmpq *g_real+2384(%rip)
.globl stub_glTexEnvi
stub_glTexEnvi:
  jmpq *g_real+2392(%rip)
.globl stub_glTexEnviv
stub_glTexEnviv:
  jmpq *g_real+2400(%rip)
.globl stub_glTexGend
stub_glTexGend:
  jmpq *g_real+2408(%rip)
.globl stub_glTexGendv
stub_glTexGendv:
  jmpq *g_real+2416(%rip)
.globl stub_glTexGenf
stub_glTexGenf:
  jmpq *g_real+2424(%rip)
.globl stub_glTexGenfv
stub_glTexGenfv:
  jmpq *g_real+2432(%rip)
.globl stub_glTexGeni
stub_glTexGeni:
  jmpq *g_real+2440(%rip)
.globl stub_glTexGeniv
stub_glTexGeniv:
  jmpq *g_real+2448(%rip)
.globl stub_glTexImage1D
stub_glTexImage1D:
  jmpq *g_real+2456(%rip)
.globl stub_glTexImage2D
stub_glTexImage2D:
  jmpq *g_real+2464(%rip)
.globl stub_glTexParameterf
stub_glTexParameterf:
  jmpq *g_real+2472(%rip)
.globl stub_glTexParameterfv
stub_glTexParameterfv:
  jmpq *g_real+2480(%rip)
.globl stub_glTexParameteri
stub_glTexParameteri:
  jmpq *g_real+2488(%rip)
.globl stub_glTexParameteriv
stub_glTexParameteriv:
  jmpq *g_real+2496(%rip)
.globl stub_glTexSubImage1D
stub_glTexSubImage1D:
  jmpq *g_real+2504(%rip)
.globl stub_glTexSubImage2D
stub_glTexSubImage2D:
  jmpq *g_real+2512(%rip)
.globl stub_glTranslated
stub_glTranslated:
  jmpq *g_real+2520(%rip)
.globl stub_glTranslatef
stub_glTranslatef:
  jmpq *g_real+2528(%rip)
.globl stub_glVertex2d
stub_glVertex2d:
  jmpq *g_real+2536(%rip)
.globl stub_glVertex2dv
stub_glVertex2dv:
  jmpq *g_real+2544(%rip)
.globl stub_glVertex2f
stub_glVertex2f:
  jmpq *g_real+2552(%rip)
.globl stub_glVertex2fv
stub_glVertex2fv:
  jmpq *g_real+2560(%rip)
.globl stub_glVertex2i
stub_glVertex2i:
  jmpq *g_real+2568(%rip)
.globl stub_glVertex2iv
stub_glVertex2iv:
  jmpq *g_real+2576(%rip)
.globl stub_glVertex2s
stub_glVertex2s:
  jmpq *g_real+2584(%rip)
.globl stub_glVertex2sv
stub_glVertex2sv:
  jmpq *g_real+2592(%rip)
.globl stub_glVertex3d
stub_glVertex3d:
  jmpq *g_real+2600(%rip)
.globl stub_glVertex3dv
stub_glVertex3dv:
  jmpq *g_real+2608(%rip)
.globl stub_glVertex3f
stub_glVertex3f:
  jmpq *g_real+2616(%rip)
.globl stub_glVertex3fv
stub_glVertex3fv:
  jmpq *g_real+2624(%rip)
.globl stub_glVertex3i
stub_glVertex3i:
  jmpq *g_real+2632(%rip)
.globl stub_glVertex3iv
stub_glVertex3iv:
  jmpq *g_real+2640(%rip)
.globl stub_glVertex3s
stub_glVertex3s:
  jmpq *g_real+2648(%rip)
.globl stub_glVertex3sv
stub_glVertex3sv:
  jmpq *g_real+2656(%rip)
.globl stub_glVertex4d
stub_glVertex4d:
  jmpq *g_real+2664(%rip)
.globl stub_glVertex4dv
stub_glVertex4dv:
  jmpq *g_real+2672(%rip)
.globl stub_glVertex4f
stub_glVertex4f:
  jmpq *g_real+2680(%rip)
.globl stub_glVertex4fv
stub_glVertex4fv:
  jmpq *g_real+2688(%rip)
.globl stub_glVertex4i
stub_glVertex4i:
  jmpq *g_real+2696(%rip)
.globl stub_glVertex4iv
stub_glVertex4iv:
  jmpq *g_real+2704(%rip)
.globl stub_glVertex4s
stub_glVertex4s:
  jmpq *g_real+2712(%rip)
.globl stub_glVertex4sv
stub_glVertex4sv:
  jmpq *g_real+2720(%rip)
.globl stub_glVertexPointer
stub_glVertexPointer:
  jmpq *g_real+2728(%rip)
.globl stub_glViewport
stub_glViewport:
  jmpq *g_real+2736(%rip)
.globl stub_wglChoosePixelFormat
stub_wglChoosePixelFormat:
  jmpq *g_real+2744(%rip)
.globl stub_wglCopyContext
stub_wglCopyContext:
  jmpq *g_real+2752(%rip)
.globl stub_wglCreateContext
stub_wglCreateContext:
  jmpq *g_real+2760(%rip)
.globl stub_wglCreateLayerContext
stub_wglCreateLayerContext:
  jmpq *g_real+2768(%rip)
.globl stub_wglDeleteContext
stub_wglDeleteContext:
  jmpq *g_real+2776(%rip)
.globl stub_wglDescribeLayerPlane
stub_wglDescribeLayerPlane:
  jmpq *g_real+2784(%rip)
.globl stub_wglDescribePixelFormat
stub_wglDescribePixelFormat:
  jmpq *g_real+2792(%rip)
.globl stub_wglGetCurrentContext
stub_wglGetCurrentContext:
  jmpq *g_real+2800(%rip)
.globl stub_wglGetCurrentDC
stub_wglGetCurrentDC:
  jmpq *g_real+2808(%rip)
.globl stub_wglGetDefaultProcAddress
stub_wglGetDefaultProcAddress:
  jmpq *g_real+2816(%rip)
.globl stub_wglGetLayerPaletteEntries
stub_wglGetLayerPaletteEntries:
  jmpq *g_real+2824(%rip)
.globl stub_wglGetPixelFormat
stub_wglGetPixelFormat:
  jmpq *g_real+2832(%rip)
.globl stub_wglMakeCurrent
stub_wglMakeCurrent:
  jmpq *g_real+2848(%rip)
.globl stub_wglRealizeLayerPalette
stub_wglRealizeLayerPalette:
  jmpq *g_real+2856(%rip)
.globl stub_wglSetLayerPaletteEntries
stub_wglSetLayerPaletteEntries:
  jmpq *g_real+2864(%rip)
.globl stub_wglSetPixelFormat
stub_wglSetPixelFormat:
  jmpq *g_real+2872(%rip)
.globl stub_wglShareLists
stub_wglShareLists:
  jmpq *g_real+2880(%rip)
.globl stub_wglSwapLayerBuffers
stub_wglSwapLayerBuffers:
  jmpq *g_real+2896(%rip)
.globl stub_wglSwapMultipleBuffers
stub_wglSwapMultipleBuffers:
  jmpq *g_real+2904(%rip)
.globl stub_wglUseFontBitmapsA
stub_wglUseFontBitmapsA:
  jmpq *g_real+2912(%rip)
.globl stub_wglUseFontBitmapsW
stub_wglUseFontBitmapsW:
  jmpq *g_real+2920(%rip)
.globl stub_wglUseFontOutlinesA
stub_wglUseFontOutlinesA:
  jmpq *g_real+2928(%rip)
.globl stub_wglUseFontOutlinesW
stub_wglUseFontOutlinesW:
  jmpq *g_real+2936(%rip)
