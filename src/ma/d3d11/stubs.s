# Forwarding stubs: each export jumps to the real d3d11.dll function (g_real[i], filled in DllMain).
.text
.globl stub_D3D11CreateDeviceForD3D12
stub_D3D11CreateDeviceForD3D12:
  jmpq *g_real+0(%rip)
.globl stub_D3DKMTCloseAdapter
stub_D3DKMTCloseAdapter:
  jmpq *g_real+8(%rip)
.globl stub_D3DKMTDestroyAllocation
stub_D3DKMTDestroyAllocation:
  jmpq *g_real+16(%rip)
.globl stub_D3DKMTDestroyContext
stub_D3DKMTDestroyContext:
  jmpq *g_real+24(%rip)
.globl stub_D3DKMTDestroyDevice
stub_D3DKMTDestroyDevice:
  jmpq *g_real+32(%rip)
.globl stub_D3DKMTDestroySynchronizationObject
stub_D3DKMTDestroySynchronizationObject:
  jmpq *g_real+40(%rip)
.globl stub_D3DKMTPresent
stub_D3DKMTPresent:
  jmpq *g_real+48(%rip)
.globl stub_D3DKMTQueryAdapterInfo
stub_D3DKMTQueryAdapterInfo:
  jmpq *g_real+56(%rip)
.globl stub_D3DKMTSetDisplayPrivateDriverFormat
stub_D3DKMTSetDisplayPrivateDriverFormat:
  jmpq *g_real+64(%rip)
.globl stub_D3DKMTSignalSynchronizationObject
stub_D3DKMTSignalSynchronizationObject:
  jmpq *g_real+72(%rip)
.globl stub_D3DKMTUnlock
stub_D3DKMTUnlock:
  jmpq *g_real+80(%rip)
.globl stub_D3DKMTWaitForSynchronizationObject
stub_D3DKMTWaitForSynchronizationObject:
  jmpq *g_real+88(%rip)
.globl stub_EnableFeatureLevelUpgrade
stub_EnableFeatureLevelUpgrade:
  jmpq *g_real+96(%rip)
.globl stub_OpenAdapter10
stub_OpenAdapter10:
  jmpq *g_real+104(%rip)
.globl stub_OpenAdapter10_2
stub_OpenAdapter10_2:
  jmpq *g_real+112(%rip)
.globl stub_CreateDirect3D11DeviceFromDXGIDevice
stub_CreateDirect3D11DeviceFromDXGIDevice:
  jmpq *g_real+120(%rip)
.globl stub_CreateDirect3D11SurfaceFromDXGISurface
stub_CreateDirect3D11SurfaceFromDXGISurface:
  jmpq *g_real+128(%rip)
.globl stub_D3D11CoreCreateDevice
stub_D3D11CoreCreateDevice:
  jmpq *g_real+136(%rip)
.globl stub_D3D11CoreCreateLayeredDevice
stub_D3D11CoreCreateLayeredDevice:
  jmpq *g_real+144(%rip)
.globl stub_D3D11CoreGetLayeredDeviceSize
stub_D3D11CoreGetLayeredDeviceSize:
  jmpq *g_real+152(%rip)
.globl stub_D3D11CoreRegisterLayers
stub_D3D11CoreRegisterLayers:
  jmpq *g_real+160(%rip)
.globl stub_D3D11CreateDevice
stub_D3D11CreateDevice:
  jmpq *g_real+168(%rip)
.globl stub_D3D11CreateDeviceAndSwapChain
stub_D3D11CreateDeviceAndSwapChain:
  jmpq *g_real+176(%rip)
.globl stub_D3D11On12CreateDevice
stub_D3D11On12CreateDevice:
  jmpq *g_real+184(%rip)
.globl stub_D3DKMTCreateAllocation
stub_D3DKMTCreateAllocation:
  jmpq *g_real+192(%rip)
.globl stub_D3DKMTCreateContext
stub_D3DKMTCreateContext:
  jmpq *g_real+200(%rip)
.globl stub_D3DKMTCreateDevice
stub_D3DKMTCreateDevice:
  jmpq *g_real+208(%rip)
.globl stub_D3DKMTCreateSynchronizationObject
stub_D3DKMTCreateSynchronizationObject:
  jmpq *g_real+216(%rip)
.globl stub_D3DKMTEscape
stub_D3DKMTEscape:
  jmpq *g_real+224(%rip)
.globl stub_D3DKMTGetContextSchedulingPriority
stub_D3DKMTGetContextSchedulingPriority:
  jmpq *g_real+232(%rip)
.globl stub_D3DKMTGetDeviceState
stub_D3DKMTGetDeviceState:
  jmpq *g_real+240(%rip)
.globl stub_D3DKMTGetDisplayModeList
stub_D3DKMTGetDisplayModeList:
  jmpq *g_real+248(%rip)
.globl stub_D3DKMTGetMultisampleMethodList
stub_D3DKMTGetMultisampleMethodList:
  jmpq *g_real+256(%rip)
.globl stub_D3DKMTGetRuntimeData
stub_D3DKMTGetRuntimeData:
  jmpq *g_real+264(%rip)
.globl stub_D3DKMTGetSharedPrimaryHandle
stub_D3DKMTGetSharedPrimaryHandle:
  jmpq *g_real+272(%rip)
.globl stub_D3DKMTLock
stub_D3DKMTLock:
  jmpq *g_real+280(%rip)
.globl stub_D3DKMTOpenAdapterFromHdc
stub_D3DKMTOpenAdapterFromHdc:
  jmpq *g_real+288(%rip)
.globl stub_D3DKMTOpenResource
stub_D3DKMTOpenResource:
  jmpq *g_real+296(%rip)
.globl stub_D3DKMTQueryAllocationResidency
stub_D3DKMTQueryAllocationResidency:
  jmpq *g_real+304(%rip)
.globl stub_D3DKMTQueryResourceInfo
stub_D3DKMTQueryResourceInfo:
  jmpq *g_real+312(%rip)
.globl stub_D3DKMTRender
stub_D3DKMTRender:
  jmpq *g_real+320(%rip)
.globl stub_D3DKMTSetAllocationPriority
stub_D3DKMTSetAllocationPriority:
  jmpq *g_real+328(%rip)
.globl stub_D3DKMTSetContextSchedulingPriority
stub_D3DKMTSetContextSchedulingPriority:
  jmpq *g_real+336(%rip)
.globl stub_D3DKMTSetDisplayMode
stub_D3DKMTSetDisplayMode:
  jmpq *g_real+344(%rip)
.globl stub_D3DKMTSetGammaRamp
stub_D3DKMTSetGammaRamp:
  jmpq *g_real+352(%rip)
.globl stub_D3DKMTSetVidPnSourceOwner
stub_D3DKMTSetVidPnSourceOwner:
  jmpq *g_real+360(%rip)
.globl stub_D3DKMTWaitForVerticalBlankEvent
stub_D3DKMTWaitForVerticalBlankEvent:
  jmpq *g_real+368(%rip)
.globl stub_D3DPerformance_BeginEvent
stub_D3DPerformance_BeginEvent:
  jmpq *g_real+376(%rip)
.globl stub_D3DPerformance_EndEvent
stub_D3DPerformance_EndEvent:
  jmpq *g_real+384(%rip)
.globl stub_D3DPerformance_GetStatus
stub_D3DPerformance_GetStatus:
  jmpq *g_real+392(%rip)
.globl stub_D3DPerformance_SetMarker
stub_D3DPerformance_SetMarker:
  jmpq *g_real+400(%rip)
