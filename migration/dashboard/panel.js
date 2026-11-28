"use strict";
const $ = id => document.getElementById(id);
const nf = new Intl.NumberFormat("ru-RU");
const clock = t => new Date(t).toLocaleTimeString("ru-RU", {hour:"2-digit", minute:"2-digit"});
const activeStates = new Set(["running","in_progress","working","started"]);
const doneStates = new Set(["completed","succeeded"]);
const names = {running:"Работает",working:"Работает",started:"Работает",in_progress:"Работает",queued:"В очереди",pending:"В очереди",waiting:"Ожидание",waiting_for_input:"Ждёт ответа",completed:"Завершён",succeeded:"Завершён",cancelled:"Отменён",interrupted:"Прерван",failed:"Ошибка"};
let data, mode = "all", timerEntries = [], pending = false;

function el(tag, cls, text) {
  const node = document.createElement(tag);
  if (cls) node.className = cls;
  if (text != null) node.textContent = text;
  return node;
}
function duration(seconds) {
  if (!Number.isFinite(seconds)) return "—";
  const s = Math.max(0,Math.floor(seconds));
  const [h,m] = [Math.floor(s/3600),Math.floor(s/60)%60];
  if (h) return h+" ч "+m+" мин";
  return m ? m+" мин "+s%60+" с" : s+" с";
}
function stale() { return !data || Date.now()/1000-data.time > 20; }
function updateClock() {
  if (!data) return;
  const frozen = stale() || data.errors.includes("agents") || window.snapshotOnly;
  $("sync").textContent = window.snapshotOnly ? "Снимок" : stale() ? "Нет обновлений" : data.errors.length ? "Часть данных недоступна" : "Данные обновляются";
  $("sync").className = "connection"+(!frozen && !data.errors.length ? " live" : "");
  const messages = [];
  if (stale() && !window.snapshotOnly) messages.push("Обновления остановились. Откройте start.cmd в папке панели, чтобы возобновить их.");
  if (data.errors.length) messages.push("Не удалось прочитать: "+data.errors.map(e=>({agents:"историю T3",build:"журналы сборки",project:"трекер проекта"}[e]||e)).join(", ")+".");
  $("notice").hidden = messages.length === 0;
  $("notice").textContent = messages.join(" ");
  for (const entry of timerEntries) {
    const end = entry.end ?? (frozen ? (data.agentSample || data.time)*1000 : Date.now());
    entry.node.textContent = duration((end-entry.start)/1000);
  }
}
function renderAgents() {
  timerEntries = [];
  const agents = data.agents;
  const active = agents.filter(a=>activeStates.has(a.status));
  $("agentCount").textContent = active.length+" в работе · "+agents.length+" всего";
  const sorted = [...agents].sort((a,b)=>Number(activeStates.has(b.status))-Number(activeStates.has(a.status)) || Date.parse(b.start)-Date.parse(a.start));
  const selected = sorted.filter(a=> mode==="all" || (mode==="active" ? activeStates.has(a.status) : doneStates.has(a.status)));
  const starts = agents.map(a=>Date.parse(a.start)).filter(Number.isFinite);
  const lo = Math.min(...starts), hi = Math.max(lo+1000,...agents.map(a=>a.end?Date.parse(a.end):data.time*1000).filter(Number.isFinite));
  $("range").textContent = starts.length ? clock(lo)+" — "+clock(hi) : "Интервал работы";
  const fragment = document.createDocumentFragment();
  for (const a of selected) {
    const row = el("div","gridrow");
    const name = el("div"), link = el("a","agentTitle",a.title);
    if (data.environmentId) link.href = "t3-thread://v2/"+encodeURIComponent(data.environmentId)+"/"+a.id;
    name.append(link,el("span","model",a.model||"Модель неизвестна"));
    const running = activeStates.has(a.status);
    const badge = el("span","status "+(running?"running":doneStates.has(a.status)?"completed":a.status==="failed"?"failed":""),names[a.status]||a.status);
    const start = Date.parse(a.start), end = a.end ? Date.parse(a.end) : null;
    const value = el("span","duration", "—");
    if (Number.isFinite(start) && (Number.isFinite(end) || running))
      timerEntries.push({node:value,start,end});
    const rail = el("div","rail"), bar = el("i",running?"active":"");
    rail.setAttribute("aria-hidden","true");
    if (Number.isFinite(start)) {
      bar.style.left = (start-lo)*100/(hi-lo)+"%";
      bar.style.width = Math.max(0,((end??data.time*1000)-start)*100/(hi-lo))+"%";
      rail.append(bar);
      value.title = new Date(start).toLocaleString("ru-RU") + (end?" — "+new Date(end).toLocaleString("ru-RU"):"");
    }
    row.append(name,badge,value,rail);
    fragment.append(row);
  }
  if (!selected.length) fragment.append(el("p","empty",mode==="active"?"Сейчас нет работающих агентов.":"Здесь пока нет задач."));
  const focused = $("agents").contains(document.activeElement) ? document.activeElement.getAttribute("href") : null;
  $("agents").replaceChildren(fragment);
  if (focused) [...$("agents").querySelectorAll("a")].find(a=>a.getAttribute("href")===focused)?.focus({preventScroll:true});
  updateClock();
}
function renderBuild() {
  const byKey = Object.fromEntries(data.build.map(s=>[s.key,s]));
  const passed = key=>byKey[key]?.status==="completed";
  const steps = [
    ["Эталон C++",true],["Перенос алгоритма",true],["Проверка адаптера",true],["Интеграция CMake",true],
    ["Штатный тест",passed("grid-test")],["Линковка Telegram.exe",passed("app-build")]
  ];
  const count = steps.filter(s=>s[1]).length;
  $("stageCount").textContent = count+" из "+steps.length+" этапов";
  const next = steps.find(s=>!s[1]);
  $("segments").replaceChildren(...steps.map(s=>{const i=el("i",s[1]?"done":s===next?"inprogress":"");i.title=s[0];return i;}));
  $("next").textContent = next?"Следующий результат · "+next[0]:"Все этапы пилота прошли";
  const current = [...data.build].sort((a,b)=>b.updated-a.updated)[0];
  const estimate = [byKey["app-build"],byKey["grid-build"]].find(s=>s?.eta!=null);
  const complete = passed("grid-test")&&passed("app-build");
  const fresh = !stale() && !data.errors.includes("build");
  $("eta").textContent = complete?"Завершена":estimate&&fresh?"≈ "+Math.max(1,Math.ceil(estimate.eta/60))+" мин":"Пока без оценки";
  $("etaNote").textContent = complete?"Штатный тест и сборка клиента прошли.":estimate&&fresh?estimate.label+" · по темпу последних шагов Ninja.":current?.status==="failed"?"Последняя попытка завершилась ошибкой. Прогноз появится после возобновления сборки.":"Для прогноза нужны несколько замеров скорости активной сборки Ninja.";
  const rows = data.build.map(s=>{
    const row=el("div","buildrow"), title=el("span",null,s.label);
    if(s.total) title.append(el("small",null," · "+nf.format(s.done)+" / "+nf.format(s.total)));
    const value=s.status==="completed"?"Пройдено":s.status==="failed"?"Ошибка":"Есть журнал";
    const label=el("strong",s.status==="failed"?"fail":s.status==="completed"?"pass":"",value);
    if(s.duration) label.title="Время этапа: "+s.duration;
    row.append(title,label);return row;
  });
  $("build").replaceChildren(...(rows.length?rows:[el("p","empty","Журналы сборки пока не появились.")]));
}
window.acceptMigrationSnapshot = state=>{
  data=state;
  $("scope").textContent=data.project.scope==null?"—":nf.format(data.project.scope);
  $("verified").textContent=data.project.verified==null?"—":nf.format(data.project.verified);
  $("pilotName").textContent=data.project.pilot||"Сетка таблиц Instant View";
  $("sample").textContent="Снимок "+new Date(data.time*1000).toLocaleTimeString("ru-RU");
  renderAgents();renderBuild();
};
document.querySelectorAll("[data-mode]").forEach(button=>button.addEventListener("click",()=>{
  mode=button.dataset.mode;
  document.querySelectorAll("[data-mode]").forEach(b=>b.setAttribute("aria-pressed",String(b===button)));
  if(data)renderAgents();
}));
function load() {
  if(pending||document.hidden||window.snapshotOnly)return;
  pending=true;
  const script=el("script");script.src="snapshot.js?t="+Date.now();
  script.onload=script.onerror=()=>{pending=false;script.remove();if(!data){$("sync").textContent="Нет данных";$("notice").hidden=false;$("notice").textContent="Запустите start.cmd в папке панели.";}};
  document.head.append(script);
}
if(!window.snapshotOnly){load();setInterval(load,5000);setInterval(updateClock,1000);document.addEventListener("visibilitychange",load);}
