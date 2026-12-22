// Copyright © 2026 Caleb Cardin. All rights reserved.
module Color;

public float3 SrgbToLinear(float3 Srgb)
{
   bool3 cutoff = Srgb <= 0.04045;
   float3 lower = Srgb / 12.92;
   float3 upper = pow((Srgb + 0.055) / 1.055, 2.4);
   return select(cutoff, lower, upper);
}
