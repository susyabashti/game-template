// The large 3D view: a model to turn around, or a map to walk through, in the light of any of the game's looks.
// The browser draws a likeness. Lines around things, flat light and sunlit air only show in pictures from the game itself.
import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { Walker } from './walk.js';

const MOMENTS = ['Morning', 'Day', 'Evening'];
const SURFACES = ['Finished', 'Shape', 'Colour', 'Roughness', 'Metal', 'Relief', 'Triangles'];
const rad = THREE.MathUtils.degToRad;
const touch = matchMedia('(pointer: coarse)').matches;

// Published pages cannot fetch a model, so its shapes travel as squeezed text and its pictures as files beside it.
async function load(file) {
  const bytes = Uint8Array.from(atob(await (await fetch(file)).json()), (c) => c.charCodeAt(0));
  const whole = await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
  const { scene } = await new GLTFLoader().parseAsync(whole, '');
  return scene;
}

export class Viewer {
  constructor(canvas, { tip, stick }) {
    Object.assign(this, { canvas, tip, stick });
    this.renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.shadowMap.enabled = true;
    this.renderer.shadowMap.type = THREE.PCFShadowMap;
    this.scene = new THREE.Scene();
    this.camera = new THREE.PerspectiveCamera(40, 1, 0.05, 900);
    this.sun = new THREE.DirectionalLight();
    this.sun.castShadow = true;
    this.sun.shadow.mapSize.set(touch ? 2048 : 4096, touch ? 2048 : 4096);
    this.sun.shadow.bias = -0.0003;
    this.lamps = Array.from({ length: 6 }, () => new THREE.PointLight('#ffb45e', 0, 8, 1.6));
    this.sky = this.dome();
    this.scene.add(this.sun, this.sun.target, this.sky, ...this.lamps);
    this.around = new THREE.PMREMGenerator(this.renderer);
    this.held = new THREE.Group();
    this.scene.add(this.held);
    this.rooms = { value: [new THREE.Vector4(), new THREE.Vector4()] };
    this.turn = { yaw: 30, pitch: 14, zoom: 1 };
    this.look = { yaw: 0, pitch: 0 };
    this.keys = new Set();
    this.lean = { x: 0, y: 0 };
    this.loaded = new Map();
    this.looks = null;
    this.control();
    new ResizeObserver(() => this.size()).observe(canvas);
  }

  dome() {
    const mesh = new THREE.Mesh(new THREE.SphereGeometry(600, 32, 16), new THREE.ShaderMaterial({
      side: THREE.BackSide, depthWrite: false, toneMapped: false,
      uniforms: { top: { value: new THREE.Color() }, low: { value: new THREE.Color() }, haze: { value: new THREE.Color() }, ground: { value: new THREE.Color() } },
      vertexShader: 'varying vec3 d; void main(){ d = position; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
      fragmentShader: `varying vec3 d; uniform vec3 top, low, haze, ground;
        void main(){ float h = normalize(d).y;
        vec3 c = h < 0.0 ? mix(haze, ground, smoothstep(0.0, 0.3, -h)) : mix(mix(haze, low, smoothstep(0.0, 0.22, h)), top, smoothstep(0.18, 0.9, h));
        gl_FragColor = vec4(c, 1.0);
        #include <colorspace_fragment>
        }`,
    }));
    mesh.renderOrder = -1;
    mesh.castShadow = false;
    return mesh;
  }

  // One moment of a look from content/looks. The numbers mean the same as in engine/render/look.cpp.
  light(m) {
    const u = this.sky.material.uniforms, seen = (hex, k) => new THREE.Color(...[1, 3, 5].map((i) => (parseInt(hex.slice(i, i + 2), 16) / 255) ** 2.2 * k));
    this.moment = m;
    for (const [name, k] of [['top', 1.55], ['low', 1.5], ['haze', 1.7], ['ground', 0.62]]) {
      u[name].value = seen({ top: m.fromAbove, low: m.fromAround, haze: m.fromHorizon, ground: m.fromGround }[name], k * 0.85 * m.skyPower);
    }
    const only = new THREE.Scene(), old = this.scene.environment;
    only.add(this.sky);
    this.renderer.toneMapping = THREE.NoToneMapping;
    this.scene.environment = this.around.fromScene(only, 0.02, 1, 900).texture;
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    old?.dispose();
    u.top.value.set(m.skyTop); u.low.value.set(m.skyLow); u.haze.value.set(m.haze); u.ground.value.set(m.haze).multiplyScalar(0.8);
    this.scene.add(this.sky);
    this.scene.fog = this.map ? new THREE.FogExp2(m.haze, m.airDensity * 0.55) : null;
    this.renderer.toneMappingExposure = m.exposure * 2;
    this.canvas.style.filter = `saturate(${m.saturation}) contrast(${m.contrast})`;
    this.sun.color.set(m.sun);
    this.sun.intensity = m.sunPower;
    this.aim();
  }

  aim() {
    const heading = rad(this.map?.sunHeading ?? 215), high = rad(this.moment.sunHeight), r = this.reach ?? 1, c = this.sun.shadow.camera;
    this.sun.target.position.copy(this.middle ?? new THREE.Vector3());
    this.sun.position.set(Math.sin(heading) * Math.cos(high), Math.sin(high), -Math.cos(heading) * Math.cos(high)).multiplyScalar(r * 3).add(this.sun.target.position);
    Object.assign(c, { left: -r, right: r, top: r, bottom: -r, near: r * 0.5, far: r * 6 });
    c.updateProjectionMatrix();
    this.sun.shadow.normalBias = r * 0.0008;
    this.dirty = true;
  }

  // Rooms get little of the sky's light. It fades in towards their openings.
  dim(material) {
    material.onBeforeCompile = (s) => {
      s.uniforms.rooms = this.rooms;
      s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vPlace;').replace('#include <project_vertex>', '#include <project_vertex>\nvPlace = (modelMatrix * vec4(transformed, 1.0)).xyz;');
      s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nvarying vec3 vPlace;\nuniform vec4 rooms[${this.rooms.value.length}];`).replace('#include <lights_fragment_end>', `float open = 1.0;
        for (int i = 0; i < ${this.rooms.value.length / 2}; i++) { vec3 d = min(vPlace - rooms[i * 2].xyz, rooms[i * 2 + 1].xyz - vPlace); open = min(open, mix(1.0, 0.2, smoothstep(-0.05, 0.9, min(d.x, d.z)) * step(-0.12, d.y))); }
        irradiance *= open;
        #if defined(USE_ENVMAP) && defined(STANDARD)
        iblIrradiance *= open; radiance *= open;
        #endif
        #include <lights_fragment_end>`);
    };
  }

  async get(item) {
    if (!this.loaded.has(item.id)) this.loaded.set(item.id, await load(item.model));
    const root = this.loaded.get(item.id);
    root.traverse((o) => {
      if (!o.isMesh || o.userData.ready) return;
      o.userData.ready = true;
      const m = o.material;
      o.castShadow = o.receiveShadow = !/^(far|sky|water|glow|flame)/.test(m.name);
      for (const k of ['map', 'normalMap', 'roughnessMap']) if (m[k]) m[k].anisotropy = 8;
      if (m.name === 'puddle' || m.name === 'pane') { m.depthWrite = false; m.polygonOffset = true; m.polygonOffsetFactor = -2; m.polygonOffsetUnits = -8; }
      if (item.kind === 'map') this.dim(m);
    });
    return root;
  }

  // Puts a thing on the stage and answers with the choices to offer beside it.
  async show(item) {
    this.stop();
    this.looks ??= await (await fetch('looks.json')).json();
    const map = item.kind === 'map' ? await (await fetch(item.map)).json() : null;
    if (map) this.rooms.value = map.rooms.length ? map.rooms.flatMap(({ lo, hi }) => [new THREE.Vector4(...lo, 0), new THREE.Vector4(...hi, 0)]) : this.rooms.value;
    const root = await this.get(item);
    this.put(root, map);
    let look = Math.max(0, this.looks.findIndex((l) => l.id === item.look)), moment = 1;
    const relight = () => this.light(this.looks[look].moments[moment]);
    relight();
    const choices = [{ title: 'Time of day', options: MOMENTS, chosen: 1, press: (i) => { moment = i; relight(); } }];
    if (item.looks !== false && this.looks.length > 1) choices.push({ title: 'Look', options: this.looks.map((l) => l.name), chosen: look, press: (i) => { look = i; relight(); } });
    if (map) {
      this.walker = new Walker(map);
      choices.unshift({ title: 'Stand at', options: map.stands.map((s) => s.name), press: (i) => this.stand(map.stands[i]) });
      this.stand(map.stands[0]);
      this.tip(touch ? 'Left circle to walk, drag to look around.' : 'W A S D to walk, Shift to run, Space to jump, drag to look around.');
      this.stick.hidden = !touch;
    } else {
      choices.push({ title: 'Show', options: SURFACES, press: (i) => this.surface(root, SURFACES[i]) });
      choices.push({ title: 'For scale', options: ['Alone', 'Person of 1.8 m'], press: (i) => this.person(i === 1) });
      this.turn = { yaw: 30, pitch: 14, zoom: 1 };
      this.tip(touch ? 'Drag to turn it, pinch to come closer.' : 'Drag to turn it, scroll to come closer.');
      this.stick.hidden = true;
    }
    this.size();
    this.last = performance.now();
    this.renderer.setAnimationLoop((now) => this.frame(now));
    return choices;
  }

  put(root, map) {
    this.map = map;
    this.held.clear();
    this.held.add(root);
    const box = new THREE.Box3();
    if (map) box.set(new THREE.Vector3(...map.bounds.lo), new THREE.Vector3(...map.bounds.hi)); else box.setFromObject(root);
    this.middle = box.getCenter(new THREE.Vector3());
    this.reach = box.getSize(new THREE.Vector3()).length() / 2;
    this.lamps.forEach((l) => { l.intensity = 0; });
    if (map) return;
    const floor = new THREE.Mesh(new THREE.CircleGeometry(this.reach * 6, 64).rotateX(-Math.PI / 2), new THREE.MeshStandardMaterial({ color: '#b9aa98', roughness: 0.95 }));
    floor.position.y = box.min.y;
    floor.receiveShadow = true;
    this.floor = floor;
    this.held.add(floor);
    this.reach *= 1.25;
  }

  person(on) {
    const old = this.held.getObjectByName('person');
    if (old) this.held.remove(old);
    if (!on) { this.dirty = true; return; }
    const clay = new THREE.MeshStandardMaterial({ color: '#7f8ba0', roughness: 0.9 }), who = new THREE.Group(), box = new THREE.Box3().setFromObject(this.held.children[0]);
    const add = (r, tall, y, x = 0) => { const m = new THREE.Mesh(new THREE.CapsuleGeometry(r, tall, 6, 16), clay); m.position.set(x, y, 0); m.castShadow = true; who.add(m); };
    add(0.085, 0.68, 0.43, -0.1); add(0.085, 0.68, 0.43, 0.1); add(0.17, 0.34, 1.16); add(0.055, 0.5, 1.13, -0.25); add(0.055, 0.5, 1.13, 0.25); add(0.105, 0.05, 1.67);
    who.name = 'person';
    who.position.set(box.min.x - 0.5, box.min.y, 0);
    this.held.add(who);
    this.reach = Math.max(this.reach, 1.5);
    this.aim();
  }

  // The same model as plain clay, as its colours alone, and so on.
  surface(root, name) {
    root.traverse((o) => {
      if (!o.isMesh) return;
      const m = o.userData.own ??= o.material, flat = (o2) => new THREE.MeshBasicMaterial({ ...o2, side: m.side, toneMapped: false });
      const channel = (map, factor, which) => {
        const made = flat({ color: new THREE.Color().setScalar(factor), map });
        if (map) made.onBeforeCompile = (s) => { s.fragmentShader = s.fragmentShader.replace('#include <map_fragment>', `diffuseColor.rgb *= texture2D(map, vMapUv).${which};`); };
        made.customProgramCacheKey = () => which;
        return made;
      };
      o.material = { Finished: () => m, Shape: () => new THREE.MeshStandardMaterial({ color: '#c9c2b8', roughness: 0.85, side: m.side }), Colour: () => flat({ color: m.color, map: m.map, vertexColors: m.vertexColors }),
        Roughness: () => channel(m.roughnessMap, m.roughness, 'ggg'), Metal: () => channel(m.metalnessMap, m.metalness, 'bbb'), Relief: () => new THREE.MeshNormalMaterial({ normalMap: m.normalMap, side: m.side }),
        Triangles: () => new THREE.MeshBasicMaterial({ color: '#22304f', wireframe: true }) }[name]();
    });
    this.dirty = true;
  }

  // A still picture of a model, for its card.
  async portrait(item, face) {
    await (this.busy = (this.busy ?? Promise.resolve()).then(async () => {
      this.looks ??= await (await fetch('looks.json')).json();
      const root = await this.get(item);
      if (this.running) return;
      this.put(root, null);
      this.light(this.looks[Math.max(0, this.looks.findIndex((l) => l.id === item.look))].moments[1]);
      Object.assign(this.turn, { yaw: item.yaw ?? 30, pitch: 14, zoom: 1.1 });
      this.renderer.setPixelRatio(1);
      this.renderer.setSize(face.width, face.height, false);
      this.orbit(face.width / face.height);
      this.renderer.render(this.scene, this.camera);
      const to = face.getContext('2d');
      to.filter = this.canvas.style.filter;
      to.drawImage(this.canvas, 0, 0);
    }));
  }

  stop() {
    this.renderer.setAnimationLoop(null);
    this.running = false;
    this.walker = null;
    this.keys.clear();
  }

  size() {
    const w = this.canvas.clientWidth, h = this.canvas.clientHeight;
    if (!w || !h) return;
    this.running = true;
    this.renderer.setPixelRatio(Math.min(devicePixelRatio, 1.75));
    this.renderer.setSize(w, h, false);
    this.dirty = true;
  }

  // On a spot, looking at a point.
  stand({ at, to }) {
    const way = new THREE.Vector3(...to).sub(new THREE.Vector3(at[0], at[1] + this.walker.eye, at[2])).normalize();
    this.walker.at.set(...at);
    this.walker.speed.set(0, 0, 0);
    this.walker.grounded = true;
    this.look = { yaw: Math.atan2(-way.x, -way.z), pitch: Math.asin(way.y) };
    this.dirty = true;
  }

  orbit(aspect) {
    const { yaw, pitch, zoom } = this.turn, y = rad(yaw), p = rad(pitch), c = this.camera;
    c.fov = 32;
    c.aspect = aspect;
    c.position.set(Math.sin(y) * Math.cos(p), Math.sin(p), Math.cos(y) * Math.cos(p)).multiplyScalar((this.reach * 0.86) / Math.sin(rad(c.fov / 2)) / Math.min(1, aspect) / zoom).add(this.middle);
    c.position.y = Math.max(c.position.y, this.floor.position.y + 0.02);
    c.lookAt(this.middle);
    c.updateProjectionMatrix();
  }

  walk(dt) {
    const on = (...k) => (k.some((c) => this.keys.has(c)) ? 1 : 0), w = this.walker, c = this.camera;
    let x = on('KeyD', 'ArrowRight') - on('KeyA', 'ArrowLeft') + this.lean.x, y = on('KeyW', 'ArrowUp') - on('KeyS', 'ArrowDown') + this.lean.y;
    const far = Math.hypot(x, y);
    if (far > 1) { x /= far; y /= far; }
    const speed = on('ShiftLeft', 'ShiftRight') || Math.hypot(this.lean.x, this.lean.y) > 0.92 ? 6.6 : 4.6, sin = Math.sin(this.look.yaw), cos = Math.cos(this.look.yaw);
    w.step(dt, (x * cos - y * sin) * speed, (-x * sin - y * cos) * speed, this.jump, on('KeyC'));
    this.jump = false;
    const eye = new THREE.Vector3(w.at.x, w.at.y + w.eye, w.at.z);
    if (eye.distanceToSquared(c.position) > 1e-8) this.dirty = true;
    c.position.copy(eye);
    c.rotation.set(this.look.pitch, this.look.yaw, 0, 'YXZ');
    const fov = 68, aspect = this.canvas.clientWidth / this.canvas.clientHeight;
    if (c.fov !== fov || c.aspect !== aspect) { Object.assign(c, { fov, aspect }); c.updateProjectionMatrix(); }
    if (!this.dirty) return;
    const near = this.map.lamps.map((at) => ({ at, far: Math.hypot(at[0] - eye.x, (at[1] - eye.y) * 2, at[2] - eye.z) })).sort((a, b) => a.far - b.far);
    this.lamps.forEach((l, i) => { if (near[i]) { l.position.set(...near[i].at); l.intensity = 4.5 * this.moment.lamps; } });
  }

  frame(now) {
    const dt = Math.min(0.05, (now - this.last) / 1000);
    this.last = now;
    if (this.walker) this.walk(dt); else if (this.dirty) this.orbit(this.canvas.clientWidth / this.canvas.clientHeight);
    if (!this.dirty) return;
    this.dirty = false;
    this.renderer.render(this.scene, this.camera);
  }

  control() {
    const c = this.canvas, down = new Map(), zoom = (k) => { this.turn.zoom = Math.min(6, Math.max(0.5, this.turn.zoom * k)); this.dirty = true; };
    const apart = () => { const [a, b] = [...down.values()]; return Math.hypot(a[0] - b[0], a[1] - b[1]); };
    const swing = (x, y) => {
      if (this.walker) { this.look.yaw += x * 0.0045; this.look.pitch = Math.max(-1.4, Math.min(1.4, this.look.pitch + y * 0.0045)); }
      else { this.turn.yaw -= x * 0.45; this.turn.pitch = Math.max(-10, Math.min(88, this.turn.pitch + y * 0.35)); }
      this.dirty = true;
    };
    c.addEventListener('pointerdown', (e) => { c.setPointerCapture(e.pointerId); down.set(e.pointerId, [e.clientX, e.clientY]); });
    c.addEventListener('pointermove', (e) => {
      const was = down.get(e.pointerId);
      if (!was) return;
      const gap = down.size === 2 ? apart() : 0;
      if (down.size === 1) swing(e.clientX - was[0], e.clientY - was[1]);
      down.set(e.pointerId, [e.clientX, e.clientY]);
      if (gap && !this.walker) zoom(apart() / gap);
    });
    for (const t of ['pointerup', 'pointercancel']) c.addEventListener(t, (e) => down.delete(e.pointerId));
    c.addEventListener('wheel', (e) => { e.preventDefault(); if (!this.walker) zoom(Math.exp(-e.deltaY * 0.0014)); }, { passive: false });
    c.addEventListener('keydown', (e) => {
      if (this.walker) {
        if (e.code === 'Space' && !e.repeat) this.jump = true;
        if (e.code === 'Space' || e.code.startsWith('Arrow')) e.preventDefault();
        this.keys.add(e.code);
        return;
      }
      const by = { ArrowLeft: [18, 0], ArrowRight: [-18, 0], ArrowUp: [0, 14], ArrowDown: [0, -14] }[e.key];
      if (by) { e.preventDefault(); swing(...by); }
      if ('+=-'.includes(e.key)) zoom(e.key === '-' ? 1 / 1.15 : 1.15);
    });
    addEventListener('keyup', (e) => this.keys.delete(e.code));
    addEventListener('blur', () => this.keys.clear());
    const knob = this.stick.firstElementChild, steer = (e) => {
      const r = this.stick.getBoundingClientRect();
      let x = (e.clientX - r.left - r.width / 2) / 46, y = (e.clientY - r.top - r.height / 2) / 46;
      const far = Math.hypot(x, y);
      if (far > 1) { x /= far; y /= far; }
      this.lean = { x, y: -y };
      knob.style.transform = `translate(${x * 34}px, ${y * 34}px)`;
    };
    this.stick.addEventListener('pointerdown', (e) => { this.stick.setPointerCapture(e.pointerId); steer(e); });
    this.stick.addEventListener('pointermove', (e) => { if (this.stick.hasPointerCapture(e.pointerId)) steer(e); });
    for (const t of ['pointerup', 'pointercancel']) this.stick.addEventListener(t, () => { this.lean = { x: 0, y: 0 }; knob.style.transform = ''; });
  }
}
