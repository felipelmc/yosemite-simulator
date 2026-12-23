// Telephoto observation only. Estimate the circle of confusion from
// reciprocal depth and magnification. Blur in linear HDR before the
// tone curve. Reject out-of-plane samples across the sharp silhouette.
float3 refocus(float3 color, float2 uv, float2 px, float z, constant Frame &f, texture2d<float> image,
               depth2d<float> depth, thread float &defocus) {
  if (f.optics.y <= .001 || f.optics.x < .4)
    return color;
  float subject = f.optics.x;
  float tolerance = clamp(.029 * subject, .105, .59);
  float delta = max(0., abs(z - subject) - tolerance) / max(.0001, z * subject);
  float radius = min(.0066, .00283 * f.optics.z * f.optics.z * delta) * f.optics.y;
  if (radius < .31 * px.y)
    return color;
  defocus = smoothstep(.31, 1.86, radius / px.y);
  float3 sum = color;
  float weight = 1.;
  float2 disk = float2(.63, .7766);
  float2 extent = radius * float2(px.x / px.y, 1.);
  float farSign = z > subject ? 1. : -1.;
  float k = farSign / (max(.000001, delta) * .75);
  for (int i = 0; i < 24; i++) {
    float t = (float(i) + .5) / 24.;
    float2 tap = uv + disk * extent * sqrt(t);
    float other = depth.sample(nearPixel, tap) / .14;
    float covers = smoothstep(.015, .32 + .46 * t, k * (1. / subject - other));
    sum += image.sample(lin, tap).rgb * covers;
    weight += covers;
    disk = float2(-.737369 * disk.x - .67549 * disk.y, .67549 * disk.x - .737369 * disk.y);
  }
  return mix(color, sum / weight, defocus);
}
