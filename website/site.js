'use strict';
const $ = selector => document.querySelector(selector);
const all = selector => [...document.querySelectorAll(selector)];
const menu = $('#menu');
const nav = $('#nav');
function toggleNav(open) {
  menu.setAttribute('aria-expanded', String(open));
  nav.classList.toggle('open', open);
}
menu.onclick = () => toggleNav(!nav.classList.contains('open'));
document.addEventListener('click', e => {
  if (!menu.contains(e.target)) toggleNav(false);
});
document.addEventListener('keydown', e => {
  if (e.key === 'Escape' && nav.classList.contains('open')) {
    toggleNav(false);
    menu.focus();
  }
});
nav.addEventListener('focusout',e => {
  if (!nav.contains(e.relatedTarget) && e.relatedTarget !== menu) toggleNav(false);
});
function updateNav() {
  const links = all('#nav a[href^="#"]');
  let current = links[0];
  for (const link of links) {
    if ($(link.hash)?.getBoundingClientRect().top <= 115) current = link;
    link.removeAttribute('aria-current');
  }
  current?.setAttribute('aria-current','location');
}
window.addEventListener('scroll', updateNav, {passive:true});
updateNav();
function selectGroup(selector, callback) {
  const buttons = all(selector);
  buttons.forEach(b => b.onclick = () => {
    buttons.forEach(item => item.setAttribute('aria-pressed',String(item === b)));
    callback(b);
  });
}
if ($('#split')) {
  const split = $('#split');
  const range = split.querySelector('input');
  const [before, after] = split.querySelectorAll('.flag');
  function positionLabels() {
    // Keep the full badge on its own side, with space for the divider.
    // Visibility preserves its size for the next measurement.
    const bounds = split.getBoundingClientRect();
    const edge = bounds.left + bounds.width * range.valueAsNumber / 100;
    const leftEnd = before.getBoundingClientRect().right;
    const rightStart = after.getBoundingClientRect().left;
    before.style.visibility = edge - leftEnd >= 5 ? 'visible' : 'hidden';
    after.style.visibility = rightStart - edge >= 5 ? 'visible' : 'hidden';
  }
  function updateSplit() {
    split.style.setProperty('--cut',range.value + '%');
    range.setAttribute('aria-valuetext',range.value + '% original, ' + (100-range.value) + '% processed');
    positionLabels();
  }
  range.addEventListener('input',updateSplit);
  window.addEventListener('pageshow',updateSplit);
  const labelObserver = new ResizeObserver(positionLabels);
  [split,before,after].forEach(element => labelObserver.observe(element));
  updateSplit();
  selectGroup('[data-effect]', b => {
    const vintage = b.dataset.effect === 'vintage';
    $('#after').src = 'media/' + b.dataset.effect + '.png';
    $('#after').alt = vintage ? 'Native Vintage output with sepia ridgelines' : 'Native Pixelate output with square blocks of colour';
    $('#recipe').textContent = vintage ? 'sepia → contrast=90 → brightness=8' : 'pixelate=12 → 12 × 12 pixel blocks';
  });
  const descriptions = {
    'adjust-1280':'Image Studio showing a split brightness preview',
    batch:'Batch Studio with an image in the export queue, a recipe selector and output options',
    document:'Document Studio showing grayscale, contrast, sharpening and threshold controls',
    recipe:'Forge Recipes with grayscale and crop steps in order',
    laboratory:'Forge Lab showing RGB planes and an edge kernel trace'
  };
  selectGroup('[data-screen]', b => {
    all('[data-screen]').forEach(v => v.nextElementSibling.hidden = v !== b);
    const name = b.dataset.screen;
    $('#workspace').src = 'media/' + name + '.webp';
    $('#workspace').alt = descriptions[name];
    $('#screen-name').textContent = b.lastChild.textContent;
  });
  // Display only. Values recorded from the bundled landscape via pixelforge inspect.
  const values = [
    [83,83,83,84,84,84,255,255,255],
    [118,118,118,119,119,119,213,213,213],
    [145,145,145,145,145,145,137,137,137]
  ];
  const operators = {
    edges:{weight:4,acc:[-170,-93,8],rgb:[170,93,8]},
    sharpen:{weight:5,acc:[-86,26,153],rgb:[0,26,153]}
  };
  let op = 'edges', channel = 0;
  function matrix(id, title, cells) {
    const box = $(id);
    box.setAttribute('aria-label',title + ', by rows. ' + cells.join(', '));
    box.replaceChildren(...cells.map(n => {
      const el = document.createElement('span');
      el.textContent = n;
      return el;
    }));
  }
  function trace() {
    const {weight,acc,rgb} = operators[op], v = values[channel];
    const label = ['Red','Green','Blue'][channel];
    $('#channel-name').textContent = label;
    matrix('#neighbours',label + ' channel samples',v);
    matrix('#kernel',op + ' weights',[0,-1,0,-1,weight,-1,0,-1,0]);
    $('#sum').textContent = weight+' × '+v[4]+' − '+[v[3],v[5],v[1],v[7]].join(' − ')+' = '+acc[channel];
    $('#explain').textContent = (op === 'edges' ? 'Take the absolute value' : 'Keep the signed sum') +
      ', then clamp to 0–255. ' + label + ' becomes ' + rgb[channel] + '.';
    $('#rgb').textContent = 'Output   RGB ('+rgb.join(', ')+')';
  }
  selectGroup('[data-op]',b => {op=b.dataset.op; trace()});
  selectGroup('[data-channel]',b => {channel=Number(b.dataset.channel); trace()});
  trace();
  const viewer = $('#viewer'), image = $('#view-img'), motion = matchMedia('(prefers-reduced-motion: reduce)');
  const frames = [
    ['0000',5,'Open Studio'],['0005',1,'Load the landscape'],['0006',6,'Apply grayscale'],
    ['0012',1,'Adjust brightness'],['0013',6,'Preview brightness'],['0019',1,'Apply the preview'],
    ['0020',5,'Inspect the histogram'],['0025',6,'Save a new PNG'],['0031',1,'Open another image']
  ];
  let index = 0, timer = null;
  function stop() {
    clearTimeout(timer); timer = null;
    $('#play').textContent = index === frames.length-1 ? 'Replay' : 'Play';
  }
  function render() {
    const [file,,title] = frames[index];
    image.src = 'media/'+file+'.webp';
    image.alt = title + ' in the recorded desktop workflow';
    $('#caption').textContent = (index+1)+' / '+frames.length+'  ·  '+title;
    $('#prev').disabled = !index;
    $('#next').disabled = index === frames.length-1;
  }
  function schedule() {
    $('#play').textContent = 'Pause';
    timer = setTimeout(() => {
      if (index === frames.length-1) return stop();
      index++; render(); schedule();
    },frames[index][1]*150);
  }
  function zoom(actual) {
    image.classList.toggle('actual',actual);
    $('#zoom').setAttribute('aria-pressed',String(actual));
    $('#zoom').textContent = actual ? 'Fit' : '1:1';
    $('#view-body').scrollTo(0,0);
  }
  $('#zoom').onclick = () => zoom(!image.classList.contains('actual'));
  function openViewer(src, title, demo=false) {
    stop();
    $('#viewer-title').textContent = demo ? 'Studio walkthrough' : 'PixelForge Studio';
    $('#playback').hidden = !demo;
    $('#viewer-note').textContent = demo ? 'Linux desktop recording · Silent · Paused during file dialogs. Step through the stills with the arrow keys.' : title;
    image.src = src; image.alt = title;
    zoom(false); viewer.showModal();
    if (demo) {
      index = 0; render(); stop();
      frames.forEach(([name]) => {const frame = new Image(); frame.src = 'media/'+name+'.webp'});
      if (!motion.matches) schedule();
    }
  }
  all('.shot').forEach(button => button.onclick = () => {
    const picture = button.querySelector('img');
    openViewer(picture.src,picture.alt);
  });
  $('.enlarge').onclick = () => $('.product .shot').click();
  $('#inspector').onclick = () => openViewer('media/inspect-1024.webp','Pixel Inspector at (0, 0) with committed RGB values and a histogram');
  $('#demo').onclick = () => openViewer('media/0000.webp','Studio walkthrough',true);
  $('#play').onclick = () => {
    if (timer !== null) return stop();
    if (index === frames.length-1) { index = 0; render() }
    schedule();
  };
  function step(delta) {
    index = Math.min(frames.length-1,Math.max(0,index+delta)); stop(); render();
  }
  $('#prev').onclick = () => step(-1);
  $('#next').onclick = () => step(1);
  viewer.onkeydown = e => {
    if ($('#playback').hidden) return;
    if (e.key === 'ArrowLeft' || e.key === 'ArrowRight') {
      e.preventDefault(); step(e.key === 'ArrowLeft'?-1:1);
    }
  };
  $('#close').onclick = () => viewer.close();
  viewer.onclose = stop;
  viewer.onclick = e => {
    if (e.target === viewer) {
      const r=viewer.getBoundingClientRect();
      if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom) viewer.close();
    }
  };
  motion.addEventListener('change',()=>{ if (motion.matches) stop() });
}

// PF-DIST-M02 download states. State A (pending) is the static default.
// State B is supplied only by the local verification fixture or by an
// explicitly approved post-publication download-config.js.
function initDownloadState() {
  const card = $('#download-card');
  if (!card) return;
  const hero = $('#hero-download');
  const pendingButton = $('#download-button');
  const activeLink = $('#download-link');
  const stateLabel = $('#download-state');
  const statusText = $('#preview-state-text');
  const status = $('#preview-state');
  const intro = $('#download-intro');
  const availability = $('#availability');
  const links = {
    release: $('#release-notes-link'),
    source: $('#source-link'),
    license: $('#license-link')
  };
  const pendingHrefs = {
    release: links.release?.getAttribute('href'),
    source: links.source?.getAttribute('href'),
    license: links.license?.getAttribute('href')
  };
  const pendingIntro = intro?.textContent;
  const isOwnedHttpsUrl = (value, download = false) => {
    if (typeof value !== 'string') return false;
    try {
      const url = new URL(value);
      if (url.protocol !== 'https:' || url.hostname !== 'github.com' || url.username || url.password) return false;
      const base = '/AshwinVibhuti-1509/PixelForge/';
      if (!url.pathname.startsWith(base)) return false;
      return !download || url.pathname.startsWith(base + 'releases/download/');
    } catch (_) {
      return false;
    }
  };
  const config = window.PIXELFORGE_DOWNLOAD_STATE;
  const available = config && config.state === 'available' && isOwnedHttpsUrl(config.url, true);
  if (!available) {
    card.dataset.downloadState = 'pending';
    pendingButton.hidden = false;
    pendingButton.disabled = true;
    activeLink.hidden = true;
    activeLink.setAttribute('href', '#');
    hero?.setAttribute('href', '#download');
    if (statusText) statusText.textContent = 'Preview · Not yet available';
    status?.classList.remove('available');
    if (stateLabel) stateLabel.textContent = 'Development preview · Unsigned · Deployment candidate';
    if (intro && pendingIntro) intro.textContent = pendingIntro;
    if (availability) availability.textContent = 'Download unavailable until release. Pending owner approval and public release verification.';
    for (const key of Object.keys(links)) {
      if (links[key] && pendingHrefs[key]) links[key].setAttribute('href', pendingHrefs[key]);
    }
    return;
  }
  const assetName = 'PixelForge-Studio-0.4.3-dev-Windows-x64.zip';
  card.dataset.downloadState = 'available';
  pendingButton.hidden = true;
  pendingButton.disabled = true;
  activeLink.hidden = false;
  activeLink.setAttribute('href', config.url);
  activeLink.setAttribute('download', assetName);
  activeLink.setAttribute('rel', 'noopener');
  hero?.setAttribute('href', config.url);
  if (statusText) statusText.textContent = 'Development preview · Available on GitHub';
  status?.classList.add('available');
  if (stateLabel) stateLabel.textContent = 'Development preview · Unsigned · Public pre-release';
  if (intro) intro.textContent = 'The unsigned Windows x64 development preview is available from the verified GitHub pre-release. Compare the ZIP with SHA-256 before extracting, use short paths, and keep the DLLs and plugin folders together.';
  if (availability) availability.textContent = 'Unsigned development preview · Verify SHA-256 after download.';
  const refs = {
    release: config.releaseNotesUrl,
    source: config.sourceUrl,
    license: config.licenseUrl
  };
  for (const key of Object.keys(links)) {
    if (links[key] && isOwnedHttpsUrl(refs[key])) links[key].setAttribute('href', refs[key]);
  }
}
initDownloadState();
