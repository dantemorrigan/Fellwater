// Vertex offset in centimetres, added to the existing wind. The trail follows
// the actual feet (including jumps), never the camera or an intended move.
float3 d = PointWS - Boots.xyz;
[branch] if (Boots.w <= 0.0 || dot(d,d) > 540.0 * 540.0) return 0.0;

// Project onto the two most recent sections of the path. Keep the strongest
// contact so crossing a recent track does not double the displacement.
float4 samples[3] = { Boots, Stride, Trail };
float influence = 0.0;
float3 offset = d;
float weight = 0.0;
[unroll] for (int i=0; i<2; ++i)
{
    float3 from = PointWS - samples[i].xyz;
    float3 segment = samples[i+1].xyz - samples[i].xyz;
    float t = saturate(dot(from.xy,segment.xy) / max(0.01,dot(segment.xy,segment.xy)));
    float3 local = from - segment*t;
    float height = local.z - clamp(local.z, 24.0, 155.0);
    float range = dot(local.xy,local.xy) + height*height;
    float age = i == 0 ? 0.21*t : 0.21 + 0.46*t;
    float decay = 1.0 - smoothstep(0.0, 0.67, age);
    float strength = (1.0 - smoothstep(64.0, RADIUS*RADIUS, range)) * decay;
    if (strength > influence)
    {
        influence = strength;
        offset = local;
        weight = lerp(samples[i].w, samples[i+1].w, t);
    }
}
float2 travel = Motion.xy;
float2 away = offset.xy + travel * 14.0;
away *= rsqrt(dot(away,away) + 110.0);
float foot = 1.0 - smoothstep(4.0, 74.0, offset.z);
float shoulder = smoothstep(123.0, 183.0, offset.z);
float pressure = foot * weight;
float3 bend;
RESPONSE
return bend * influence;
