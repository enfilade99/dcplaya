--- @file     radio_vis.lua
--- @date     2026/11/16
--- @brief    All 18 DCPlaya 2D visualizers now live in the native C plugin
---           vis2d.lez for full speed. The list below is kept empty so the
---           engine stays compatible with lua/radio.lua.

radio_vis_loaded = nil

rv_sin = sin
rv_cos = cos

-- colour stops for a level : green, yellow, red  (a, r, g, b)
function rv_heat(x, a)
   if x < 0 then x = 0 end
   if x > 1 then x = 1 end
   if x < 0.5 then
      return a, 0.15 + 1.7 * x, 1.0, 0.25 - 0.3 * x
   end
   return a, 1.0, 1.0 - 1.7 * (x - 0.5), 0.10
end

-- rainbow along the bands
function rv_hue(x, a)
   x = x - floor(x)
   local k = x * 6
   local f = k - floor(k)
   if k < 1 then return a, 1, f, 0.1
   elseif k < 2 then return a, 1 - f, 1, 0.1
   elseif k < 3 then return a, 0.1, 1, f
   elseif k < 4 then return a, 0.1, 1 - f, 1
   elseif k < 5 then return a, f, 0.1, 1
   end
   return a, 1, 0.1, 1 - f
end

function rv_box(dl, x, y, w, h, a, r, g, b)
   dl_draw_box1(dl, x, y, x+w, y+h, 0, a, r, g, b)
end

function rv_grad(dl, x, y, w, h, a1, r1, g1, b1, a2, r2, g2, b2)
   dl_draw_box(dl, x, y, x+w, y+h, 0, a1, r1, g1, b1, a2, r2, g2, b2, 2)
end

-- All 18 2D visualizers are now compiled in plugins/vis/vis2d/ (vis2d.lez).
radio_vis_list = {}

-- ----------------------------------------------------------------------
-- engine
-- ----------------------------------------------------------------------

function radio_vis_create(z)
   local v = {
      front = dl_new_list(65536, 0),
      back = dl_new_list(65536, 0),
      lv = {}, pk = {}, t = 0, loud = 0, top = 1, frame = 0,
   }
   dl_set_trans(v.front, mat_trans(0, 0, z))
   dl_set_trans(v.back, mat_trans(0, 0, z))
   return v
end

-- k : index in radio_vis_list, nil to stop
function radio_vis_set(v, k)
   local def = k and radio_vis_list[k]
   v.def = def
   v.stars, v.hist = nil, nil
   if not def then
      dl_set_active2(v.front, v.back, 0)
      return
   end
   v.n = def.n
   local i
   for i = 1, def.n do
      v.lv[i] = 0
      v.pk[i] = 0
   end
end

function radio_vis_hide(v)
   dl_set_active2(v.front, v.back, 0)
end

function radio_vis_update(v, frametime)
   local def = v.def
   if not def or not fft_bands then return end
   v.t = v.t + frametime
   -- every frame : drawing every other frame made the bars jerky
   local dt = frametime
   if dt > 0.05 then dt = 0.05 end

   local raw, loud = fft_bands(def.n)
   if type(raw) ~= "table" then return end
   local n = def.n
   local i
   local mx = 0
   for i = 1, n do
      if raw[i] > mx then mx = raw[i] end
   end
   -- the scale follows the loudest thing heard lately
   v.top = v.top * (1 - 0.15 * dt)
   if mx > v.top then v.top = mx end
   if v.top < 400 then v.top = 400 end
   local sum = 0
   for i = 1, n do
      local l = sqrt(raw[i] / v.top)
      if l > 1 then l = 1 end
      -- rise fast but not in one jump, fall slowly
      local cur = v.lv[i]
      if l > cur then
	 l = cur + (l - cur) * min(1, 22 * dt)
      else
	 local old = cur - 1.6 * dt
	 if l < old then l = old end
      end
      if l < 0 then l = 0 end
      v.lv[i] = l
      local p = v.pk[i] - 0.35 * dt
      if l > p then p = l end
      v.pk[i] = p
      sum = sum + l
   end
   v.loud = sum / n
   if def.pcm and fft_pcm then
      v.pcm = fft_pcm(def.pcm)
   end

   dl_clear(v.back)
   def.fn(v, v.back, dt)
   dl_set_active2(v.back, v.front, 1)
   v.back, v.front = v.front, v.back
end

radio_vis_loaded = 1
return radio_vis_loaded
