'use strict';
const SUPPORTED_SHA = '4fe48142515bde1e18eaceca71c15db0713a58656e72709306c5abfe72c000ed';
const SUPPORTED_SIZE = 7169005;
// Set these to verified GitHub Release/source URLs when the owner publishes.
// Do not put personal CIA/game-data URLs here.
const RELEASE = Object.freeze({ converterUrl: 'https://github.com/Faefolk333/Wandering-Fighter-3DS/releases/latest/download/WanderingFighterConverter-Windows.zip', sourceUrl: 'https://github.com/Faefolk333/Wandering-Fighter-3DS' });
const input = document.getElementById('game-file');
const zone = document.getElementById('drop-zone');
const result = document.getElementById('check-result');
const submit = document.getElementById('check-file');
let selectedFile = null;
function selectFile(file) {
  selectedFile = file || null;
  document.getElementById('file-name').textContent = file ? file.name : 'No file selected';
  submit.disabled = !file;
  result.className = '';
  result.textContent = file ? 'Ready for a local version check. Your EXE will not run.' : 'Only a local SHA-256 check. Nothing leaves your browser.';
}
input.addEventListener('change', () => selectFile(input.files[0]));
for (const name of ['dragenter', 'dragover']) zone.addEventListener(name, e => { e.preventDefault(); zone.classList.add('dragging'); });
for (const name of ['dragleave', 'drop']) zone.addEventListener(name, e => { e.preventDefault(); zone.classList.remove('dragging'); });
zone.addEventListener('drop', e => selectFile(e.dataTransfer.files[0]));
document.getElementById('checker').addEventListener('submit', async e => {
  e.preventDefault();
  const file = selectedFile;
  if (!file) return;
  submit.disabled = true;
  try {
    if (file.size !== SUPPORTED_SIZE) throw new Error('This is not the supported original EXE. Expected 7,169,005 bytes. No conversion was attempted.');
    if (!globalThis.crypto?.subtle) throw new Error('Secure local hashing is unavailable. Open this page over HTTPS/localhost, or use the Windows tool.');
    result.textContent = 'Checking the original game locally…';
    const bytes = await file.arrayBuffer();
    const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
    const hash = Array.from(digest, value => value.toString(16).padStart(2, '0')).join('');
    if (selectedFile !== file) return;
    if (hash !== SUPPORTED_SHA) throw new Error('The EXE has the right size but a different checksum. Use the supported unmodified English game.');
    result.className = 'good';
    result.textContent = 'Supported game verified. Use the Windows converter to create your personal CIA. Your file was not uploaded or executed.';
  } catch (error) {
    if (selectedFile === file) { result.className = 'bad'; result.textContent = error.message; }
  } finally { submit.disabled = !selectedFile; }
});
function releaseLink(id, url) {
  if (!url) return false;
  const parsed = new URL(url);
  if (parsed.protocol !== 'https:' || parsed.hostname !== 'github.com') throw new Error('Release links must be HTTPS GitHub URLs');
  const link = document.getElementById(id); link.href = parsed.href; link.removeAttribute('aria-disabled'); link.classList.remove('disabled'); link.hidden = false;
  return true;
}
if (releaseLink('download-converter', RELEASE.converterUrl)) document.getElementById('download-status').textContent = 'Windows 10/11 (64-bit). Required tools download automatically on the first build.';
releaseLink('source-link', RELEASE.sourceUrl);
const dialog = document.getElementById('image-dialog');
for (const button of document.querySelectorAll('[data-shot]')) button.addEventListener('click', () => {
  document.getElementById('large-shot').src = button.dataset.shot;
  dialog.showModal();
});
document.getElementById('close-dialog').addEventListener('click', () => dialog.close());
dialog.addEventListener('click', e => { if (e.target === dialog) dialog.close(); });
