// Copyright © 2026 Caleb Cardin. All rights reserved.
module Frame;
__exported import ShaderTypes;

[[vk::push_constant]]
internal ConstantBuffer<PushData> pc;

public ReadPtr<FrameData> GetFrameData() {return ReadPtr<FrameData>(pc->pFrame);}

public ReadPtr<T> GetDrawParams<T>() {return ReadPtr<T>(pc->pDraw);}
