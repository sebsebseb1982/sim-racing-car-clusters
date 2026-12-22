-- Ajoute les feux de croisement au paquet OutGauge de BeamNG.drive, qui ne transmet que les feux de route.
-- La carte s'en sert pour l'eclairage de nuit des cadrans (LIGHT_LOWBEAM dans src/outgauge.h).
-- Le protocole du jeu n'est pas remplace : sa fonction fillStruct() est completee, en memoire, a chaque
-- chargement d'un vehicule. Le reste du paquet est inchange.
local M = {}

local DL_LOWBEAM = 2 ^ 14  -- bit que le jeu n'utilise pas (il s'arrete a 2 ^ 11)

local function onExtensionLoaded()
  -- Le meme module que celui de protocols.lua : require() renvoie toujours la meme table
  local outgauge = require("protocols/outgauge")
  if outgauge.carClusterLights then return end  -- deja complete
  outgauge.carClusterLights = true

  local fillStruct = outgauge.fillStruct
  outgauge.fillStruct = function(o, dtSim)
    fillStruct(o, dtSim)
    o.dashLights = bit.bor(o.dashLights, DL_LOWBEAM)
    if electrics.values.lowbeam == 1 then o.showLights = bit.bor(o.showLights, DL_LOWBEAM) end
  end
end

M.onExtensionLoaded = onExtensionLoaded

return M
