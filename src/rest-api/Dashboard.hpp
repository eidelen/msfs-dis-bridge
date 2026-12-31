#pragma once

inline constexpr char dashboard[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>MSFS DIS Bridge</title>
<style>
body{margin:0;min-height:100vh;display:grid;place-content:center;justify-items:center;gap:24px;background:#eef3f6;color:#132e42;font-family:"Segoe UI",sans-serif}
h1{margin:0;font-size:26px;letter-spacing:-.8px}
button{display:flex;align-items:center;justify-content:space-between;width:108px;padding:6px 18px 6px 6px;border:0;border-radius:28px;background:#526a79;color:white;font-family:inherit;font-size:17px;font-weight:600;cursor:pointer}
button::before{content:"";width:36px;height:36px;background:white;border-radius:50%}
button[aria-checked=true]{flex-direction:row-reverse;padding:6px 6px 6px 18px;background:#08775d}
button:disabled{opacity:.6;cursor:default}
</style>
<h1>MSFS DIS Bridge</h1>
<button role="switch" aria-label="MSFS DIS Bridge" aria-checked="false" disabled>…</button>
<script>
const toggle = document.querySelector('button');
let timer, revision = 0;
async function refresh() {
  const request = ++revision;
  try {
    const response = await fetch('/api/status', {cache:'no-store', signal:AbortSignal.timeout(3000)});
    if (!response.ok) throw Error();
    const {active} = await response.json();
    if (request !== revision) return;
    toggle.setAttribute('aria-checked', String(active));
    toggle.textContent = active ? 'On' : 'Off';
    toggle.disabled = false;
  } catch {
    if (request !== revision) return;
    toggle.textContent = '…';
    toggle.disabled = true;
  }
  timer = setTimeout(refresh, 1000);
}
toggle.onclick = async () => {
  clearTimeout(timer);
  ++revision;
  toggle.disabled = true;
  const action = toggle.getAttribute('aria-checked') === 'true' ? 'stop' : 'start';
  try {
    await fetch('/api/' + action, {method:'POST', signal:AbortSignal.timeout(10000)});
  } catch (error) {
    console.error(error);
  } finally {
    refresh();
  }
};
refresh();
</script></html>)HTML";
