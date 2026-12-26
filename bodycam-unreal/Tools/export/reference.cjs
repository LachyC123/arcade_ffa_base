// Photographs the web game at the places in Import/data/tour.json, for laying beside the Unreal version. Run through the web game's play harness: PART=0/2 OUT=Reference node play.cjs 1280 720 high reference.cjs
const fs = require('fs'), path = require('path');
module.exports = async (H) => {
  const stops = JSON.parse(fs.readFileSync(path.join(__dirname, '../../Import/data/tour.json'), 'utf8')).stops, [part, parts] = (process.env.PART || '0/1').split('/').map(Number);
  await H.run(async () => { document.querySelector('[name=mode][value=elim]').checked = true; game.input.lock = () => {}; await game.start(); sim(20); game.match.phase = 'live'; game.match.left = 1e6; for (const e of [...game.hostiles]) { e.root && (e.root.visible = false); } game.hostiles.length = 0; game.player.habit = () => {}; });
  for (let i = part; i < stops.length; i += parts) {
    const s = stops[i], b64 = await H.run(async (s) => {
      const P = game.player, D = Math.PI / 180; P.reset(new V3(s.x, 0, -s.y), s.facing * D); P.pitch = P.aimPitch = s.pitch * D; if (P.torchOn !== undefined && P.torchOn !== !!s.torch) P.toggleTorch?.(); P.setTorch?.(!!s.torch, true); sim(70, { aim: !!s.aim });
      const p = game.pipe, r = game.r; p._reset = true; game.world.scene.updateMatrixWorld(); for (let k = 0; k < 5; k++) p.render(game.world.scene, game.camera, k ? 1 / 60 : 0.8, 12 + k / 60); return r.domElement.toDataURL('image/jpeg', 0.93);
    }, s); fs.mkdirSync(process.env.OUT, { recursive: true }); fs.writeFileSync(`${process.env.OUT}/${s.name}.jpg`, Buffer.from(b64.split(',')[1], 'base64')); console.log(s.name);
  }
};
