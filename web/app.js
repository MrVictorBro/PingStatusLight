'use strict';
const $=id=>document.getElementById(id);let config=null, busy=false, latest=null, refreshing=false;
let savedSites=[], rowViews=[], dragIndex=null, generation=0, manualRequest=false;
function text(tag,value){const e=document.createElement(tag);e.textContent=value;return e;}
const toastEntries=new Map();let manualToastPending=false;
function dismissToast(key){const entry=toastEntries.get(key);if(!entry)return;clearTimeout(entry.timer);entry.node.remove();toastEntries.delete(key);}
function message(value,error=false,key='message',persistent=false){
    dismissToast(key);
    const node=text('div','');node.className='toast '+(error?'toast-error':persistent?'toast-info':'toast-success');
    const icon=text('span',error?'!':persistent?'↻':'✓');icon.className='toast-icon';icon.setAttribute('aria-hidden','true');
    const content=text('span',value);content.className='toast-text';
    const close=text('button','×');close.type='button';close.className='toast-close';close.setAttribute('aria-label','Закрыть уведомление');close.onclick=()=>dismissToast(key);
    node.append(icon,content,close);if(!persistent){const bar=text('span','');bar.className='toast-progress';node.append(bar);}
    $('toasts').append(node);
    const entry={node,timer:null};toastEntries.set(key,entry);
    if(!persistent){const duration=error?8000:4000;node.style.setProperty('--toast-duration',duration+'ms');entry.timer=setTimeout(()=>dismissToast(key),duration);}
}
async function request(path,body){const options={cache:'no-store',credentials:'same-origin'};if(body!==undefined){options.method='POST';options.headers={'Content-Type':'application/json','X-PSL-Request':'1'};options.body=JSON.stringify(body);}const r=await fetch(path,options);if(!r.ok){let m='HTTP '+r.status;try{m=(await r.json()).message||m;}catch(_){}throw Error(m);}return r.json();}
const stateLabels={ONLINE:'Доступен',WARNING:'Предупреждение',OFFLINE:'Недоступен',PENDING:'Ожидание','NO WIFI':'Нет Wi-Fi',DISABLED:'Выключен'};
const translations={
 'Authentication required':'Требуется авторизация','Invalid request':'Недопустимый запрос','Restart pending':'Ожидается перезапуск','Insufficient memory':'Недостаточно памяти','Request too large':'Слишком большой запрос','Invalid JSON':'Некорректный JSON','Could not save settings':'Не удалось сохранить настройки','Saved. Device will restart.':'Настройки сохранены. Устройство перезапустится.','Saved':'Настройки сохранены','Reset failed':'Не удалось сбросить настройки','Factory settings restored. Restarting.':'Заводские настройки восстановлены. Перезапуск.','Not found':'Не найдено','Unsupported schema':'Неподдерживаемая версия конфигурации','Invalid configuration':'Некорректная конфигурация','Invalid network or admin settings':'Некорректные настройки сети или администратора','Invalid LED or monitoring values':'Некорректные настройки светодиодов или мониторинга','Slow threshold exceeds timeout':'Порог медленного ответа превышает тайм-аут','Invalid site LED':'Некорректный номер светодиода','Invalid HTTPS URL, site name or duplicate LED':'Некорректный HTTPS-адрес, название сайта или повтор номера светодиода','Invalid target, site name or duplicate LED':'Некорректный адрес, название или повтор номера светодиода','Invalid IPv4 address':'Введите корректный IPv4-адрес, например 8.8.8.8','ICMP Echo Reply':'Ответ на Ping получен','ICMP timeout':'Нет ответа на Ping (тайм-аут)','ICMP start failed':'Не удалось отправить Ping','Invalid HTTPS host':'Некорректный HTTPS-хост','Invalid HTTP host':'Некорректный HTTP/HTTPS-хост','HTTP redirect (not followed)':'HTTP-перенаправление (без перехода)' ,'Invalid URL or connection initialization':'Некорректный адрес или ошибка инициализации подключения','connection refused':'Соединение отклонено','send header failed':'Ошибка отправки заголовков','send payload failed':'Ошибка отправки данных','not connected':'Нет соединения','connection lost':'Соединение потеряно','no stream':'Нет потока данных','no HTTP server':'Нет HTTP-сервера','too less ram':'Недостаточно памяти','encoding':'Ошибка кодирования','stream write error':'Ошибка записи в поток','read Timeout':'Тайм-аут чтения','connection timeout':'Тайм-аут подключения','Wi-Fi scan failed':'Не удалось выполнить поиск сетей Wi-Fi','Wi-Fi scan not started':'Поиск сетей не запущен','Failed to fetch':'Нет связи с устройством','NetworkError when attempting to fetch resource.':'Нет связи с устройством'};
Object.assign(translations,{'Wi-Fi not connected':'Нет подключения к роутеру','No enabled resources':'Нет активных ресурсов','Resource check queued':'Внеочередная проверка запущена'});
function translate(value){return Object.prototype.hasOwnProperty.call(translations,value)?translations[value]:value;}
function updateBrightness(){$('brightnessValue').textContent=$('brightness').value+'%';}
$('brightness').addEventListener('input',updateBrightness);
$('showAdmin').onclick=()=>{const fields=$('adminFields');fields.hidden=!fields.hidden;$('showAdmin').setAttribute('aria-expanded',String(!fields.hidden));};
let foundNetworks=[];
const wait=ms=>new Promise(resolve=>setTimeout(resolve,ms));
function renderNetworks(networks){
    foundNetworks=networks.sort((a,b)=>b.rssi-a.rssi).filter((n,i,arr)=>arr.findIndex(x=>x.ssid===n.ssid&&x.open===n.open)===i);
    const select=$('networks');select.replaceChildren(new Option('Выберите сеть…',''));
    foundNetworks.forEach((n,i)=>select.append(new Option(n.ssid+' ('+n.rssi+' дБм, '+(n.open?'открытая':'защищённая')+')',String(i))));
    select.disabled=!foundNetworks.length;
    $('scanStatus').textContent=foundNetworks.length?'Найдено сетей: '+foundNetworks.length:'Видимые сети не найдены. Можно ввести SSID вручную.';
}
$('networks').onchange=()=>{const v=$('networks').value;if(v==='')return;const n=foundNetworks[Number(v)];if(!n)return;if($('ssid').value!==n.ssid)$('wifiPassword').value='';$('ssid').value=n.ssid;$('openWifi').checked=n.open;};
$('ssid').addEventListener('input',()=>{ $('networks').value='';$('openWifi').checked=false; });
$('scan').onclick=async()=>{
    if(busy||!config)return;busy=true;$('scan').disabled=true;$('networks').disabled=true;
    $('scanStatus').textContent='Поиск сетей Wi-Fi 2,4 ГГц…';
    try{await request('/api/wifi/scan',{});const deadline=Date.now()+25000;while(Date.now()<deadline){await wait(700);const r=await request('/api/wifi/scan');if(!r.scanning){renderNetworks(r.networks);return;}}throw Error('Превышено время поиска. Повторите попытку.');}
    catch(e){$('scanStatus').textContent=translate(e.message);$('networks').disabled=!foundNetworks.length;}
    finally{busy=false;$('scan').disabled=false;}
};
function protocol(url){
    if(url.startsWith('https://'))return 'HTTPS';
    if(url.startsWith('http://'))return 'HTTP';
    const parts=url.split('.');
    return parts.length===4&&parts.every(p=>/^(0|[1-9]\d{0,2})$/.test(p)&&Number(p)<=255)?'ICMP':'—';
}
function siteName(url){
    let name=url;
    try{if(protocol(url)!=='ICMP')name=new URL(url).hostname||url;}catch(_){}
    const encoder=new TextEncoder();
    let result='';for(const ch of name){if(encoder.encode(result+ch).length>48)break;result+=ch;}
    return result||'Ресурс';
}
function rememberSites(){
    config.sites.sort((a,b)=>a.led-b.led);
    savedSites=config.sites.map(s=>({...s}));
}
function siteDirty(){return JSON.stringify(config.sites)!==JSON.stringify(savedSites);}
function updateEditor(){
    const dirty=siteDirty();
    $('dirtyNotice').hidden=!dirty;$('saveSites').disabled=!dirty;
    $('add').disabled=config.sites.length>=Math.min(32,config.led.count);
    const checking=manualRequest||Boolean(latest&&latest.refresh_pending);
    const refreshButton=$('refreshSites');
    refreshButton.disabled=checking||dirty||!latest||!latest.wifi||!savedSites.some(s=>s.enabled);
    refreshButton.textContent=checking?'Проверка…':'Обновить';
    refreshButton.title=dirty?'Сначала сохраните изменения':checking?'Выполняется внеочередная проверка; HTTPS может ожидать NTP или CA':'Опросить все активные ресурсы вне очереди';
    $('resourceInfo').textContent=config.sites.length+' из '+config.led.count+' LED · Интервал '+config.monitoring.interval_sec+' сек.';
}
function renumber(){config.sites.forEach((s,i)=>s.led=i+1);}
function moveSite(from,to){
    if(from===to||from<0||to<0||from>=config.sites.length||to>=config.sites.length)return;
    const [site]=config.sites.splice(from,1);config.sites.splice(to,0,site);renumber();renderSites();
}
function resultFor(s){
    if(!s.enabled)return {state:'DISABLED',checked:false};
    const original=savedSites.find(x=>x.led===s.led&&x.url===s.url&&x.enabled===s.enabled);
    if(!original||!latest)return {state:'PENDING',checked:false};
    return latest.sites.find(x=>x.led===s.led)||{state:'PENDING',checked:false};
}
function updateRows(){
    if(!config)return;
    const colors={ONLINE:'#00ff00',WARNING:'#ffff00',OFFLINE:'#ff0000',PENDING:'#0000ff','NO WIFI':'#8000ff',DISABLED:'#202630'};
    for(const v of rowViews){
        const s=v.site,r=resultFor(s),state=r.state,p=protocol(s.url);
        const checked=r.checked&&state!=='NO WIFI'&&state!=='DISABLED';
        v.dot.style.background=colors[state]||colors.PENDING;
        v.dot.title=stateLabels[state]||state;v.dot.setAttribute('aria-label',v.dot.title);
        v.type.textContent=p;
        v.code.textContent=checked?(p==='ICMP'?(r.code===1?'OK':'Нет'):String(r.code)):'—';
        v.code.style.color=state==='WARNING'?'var(--yellow)':state==='OFFLINE'?'var(--red)':state==='ONLINE'?'var(--green)':'';
        v.ms.textContent=checked&&(p!=='ICMP'||r.code===1)?r.ms+' мс':'—';
        const detail=[stateLabels[state]||state,checked?translate(r.detail||''):'',checked?'Вся проверка: '+r.total_ms+' мс':''].filter(Boolean).join(' · ');
        v.code.title=v.ms.title=detail;v.code.setAttribute('aria-label',v.code.textContent+' · '+detail);v.ms.setAttribute('aria-label',v.ms.textContent+' · '+detail);
    }
    updateEditor();
}
function clearDrag(){dragIndex=null;for(const row of $('results').rows)row.classList.remove('dragging','drop-target');}
function renderSites(){
    const list=$('results');list.replaceChildren();rowViews=[];
    if(!config.sites.length){const tr=document.createElement('tr');const td=text('td','Нет ресурсов. Нажмите «Добавить».');td.colSpan=7;td.className='empty-row';tr.append(td);list.append(tr);}
    config.sites.forEach((s,i)=>{
        const tr=document.createElement('tr');
        const cell=(content,cls='')=>{const td=document.createElement('td');if(cls)td.className=cls;if(content)td.append(content);tr.append(td);return td;};
        const led=document.createElement('div');led.className='led-cell';
        const handle=text('button','⋮⋮');handle.type='button';handle.className='drag-handle';handle.draggable=true;handle.title='Перетащите для изменения порядка';handle.setAttribute('aria-label','Переместить LED '+s.led);
        handle.addEventListener('dragstart',e=>{dragIndex=i;e.dataTransfer.effectAllowed='move';e.dataTransfer.setData('text/plain',String(i));tr.classList.add('dragging');});
        handle.addEventListener('dragend',clearDrag);
        tr.addEventListener('dragover',e=>{if(dragIndex===null||dragIndex===i)return;e.preventDefault();e.dataTransfer.dropEffect='move';tr.classList.add('drop-target');});
        tr.addEventListener('dragleave',e=>{if(!tr.contains(e.relatedTarget))tr.classList.remove('drop-target');});
        tr.addEventListener('drop',e=>{if(dragIndex===null)return;e.preventDefault();const from=dragIndex;clearDrag();moveSite(from,i);});
        const dot=document.createElement('span');dot.className='led-dot';dot.setAttribute('role','img');
        // Number selector is also a touch/keyboard alternative to drag and drop.
        const position=document.createElement('select');position.className='led-position';position.title='Переместить на другую позицию';position.setAttribute('aria-label','Номер светодиода');
        config.sites.forEach((other,j)=>position.append(new Option(String(other.led),String(j))));position.value=String(i);position.disabled=config.sites.length<2;
        position.onchange=()=>moveSite(i,Number(position.value));
        led.append(handle,dot,position);cell(led);
        const input=document.createElement('input');input.type='text';input.className='url-input';input.maxLength=256;input.value=s.url;input.placeholder='http(s):// или IPv4';input.autocomplete='off';input.spellcheck=false;input.setAttribute('aria-label','Адрес LED '+s.led);
        input.addEventListener('input',()=>{s.url=input.value.trim();const original=savedSites.find(x=>x.led===s.led&&x.url===s.url);s.name=original?original.name:siteName(s.url);updateRows();});cell(input);
        const type=cell(null);const code=cell(null,'status-info');const ms=cell(null,'response status-info');code.tabIndex=0;ms.tabIndex=0;
        const check=document.createElement('input');check.type='checkbox';check.checked=s.enabled;check.setAttribute('aria-label','Включить LED '+s.led);check.onchange=()=>{s.enabled=check.checked;updateRows();};cell(check,'enabled');
        const remove=text('button','×');remove.type='button';remove.className='remove-site';remove.title='Удалить ресурс';remove.setAttribute('aria-label','Удалить LED '+s.led);remove.onclick=()=>{config.sites.splice(i,1);renumber();renderSites();};cell(remove);
        rowViews.push({site:s,dot,type,code,ms});list.append(tr);
    });updateRows();
}
function fill(){const c=config;$('ssid').value=c.network.ssid;$('hostname').value=c.network.hostname;$('username').value=c.admin.username;$('wifiPassword').value='';$('adminPassword').value='';$('openWifi').checked=false;const l=c.led,m=c.monitoring;for(const [id,v] of Object.entries({count:l.count,brightness:l.brightness,interval:m.interval_sec,timeout:m.timeout_ms,slow:m.slow_response_ms,failures:m.failure_threshold,recovery:m.recovery_threshold}))$(id).value=v;updateBrightness();renderSites();}
function collect(){const c=JSON.parse(JSON.stringify(config));c.network.ssid=$('ssid').value;c.network.hostname=$('hostname').value;c.admin.username=$('username').value;if($('openWifi').checked)c.network.password='';else if($('wifiPassword').value)c.network.password=$('wifiPassword').value;if($('adminPassword').value)c.admin.password=$('adminPassword').value;const n=id=>Number($(id).value);c.led={count:n('count'),brightness:n('brightness'),online_color:0x00FF00,warning_color:0xFFFF00,offline_color:0xFF0000};c.monitoring={interval_sec:n('interval'),timeout_ms:n('timeout'),slow_response_ms:n('slow'),failure_threshold:n('failures'),recovery_threshold:n('recovery')};return c;}
function formatUptime(seconds){const s=Math.max(0,Number(seconds)||0);return Math.floor(s/86400)+' д '+Math.floor(s%86400/3600)+' ч '+Math.floor(s%3600/60)+' мин '+s%60+' сек';}
const resetLabels={'Power On':'Включение питания','Hardware Watchdog':'Аппаратный Watchdog','Software Watchdog':'Программный Watchdog','Exception':'Исключение (аварийный сброс)','Software/System restart':'Программный перезапуск','External System':'Внешний сброс','Deep-Sleep Wake':'Выход из глубокого сна','Unknown':'Неизвестно'};
function formatBytes(n){return Number.isFinite(n)?(n/1024).toFixed(1).replace('.',',')+' КБ':'—';}
function drawStatus(d){
    const previous=latest;latest=d;
    $('connection').textContent=d.wifi?'Wi-Fi подключён':d.ap?'Точка доступа активна':'Подключение к Wi-Fi';
    $('version').textContent='v'+d.version;
    $('deviceModel').textContent='ESP8266 D1 Mini · '+d.cpu_mhz+' МГц';
    $('deviceHealth').textContent='● Работает';$('deviceHealth').classList.add('healthy');
    $('uptime').textContent=formatUptime(d.uptime_sec);
    $('heap').textContent=formatBytes(d.heap);$('heap').title=d.heap+' байт';
    $('bootCount').textContent=d.rtc_ok?d.boot_count:'недоступно';
    $('fragmentation').textContent=d.heap_fragmentation+'%';
    $('minHeap').textContent=formatBytes(d.min_heap);$('minHeap').title=d.min_heap+' байт';
    $('maxBlock').textContent=formatBytes(d.max_free_block);$('maxBlock').title=d.max_free_block+' байт';
    $('wifiSignal').textContent=d.wifi?d.rssi+' дБм':'—';$('deviceIp').textContent=d.ip;
    $('resetReason').textContent=resetLabels[d.reset_reason]||d.reset_reason||'—';$('resetInfo').textContent=d.reset_info||'';
    if(previous&&(d.uptime_sec<previous.uptime_sec||(d.rtc_ok&&previous.rtc_ok&&d.boot_count!==previous.boot_count)))$('restartNotice').textContent='Обнаружен новый запуск устройства. Проверьте причину сброса.';
    $('tls').textContent=!d.fs_ready?'LittleFS недоступна':d.config_error?'Сохранённые настройки повреждены':!d.certs_ready?'Ошибка инициализации CA-сертификатов':!d.tls_ready?'Ожидание синхронизации времени NTP':'Проверка TLS-сертификатов включена';
    if(manualToastPending&&!d.refresh_pending){manualToastPending=false;message(d.wifi?'Проверка ресурсов завершена':'Проверка прервана: нет подключения к роутеру',!d.wifi,'refresh');}
    updateRows();
}
async function refresh(){
    if(busy||manualRequest||!config||refreshing)return;refreshing=true;const revision=generation;
    try{const d=await request('/api/status');if(revision===generation&&!busy)drawStatus(d);}
    catch(e){if(revision===generation&&!busy){$('connection').textContent='Нет ответа от устройства';$('deviceHealth').textContent='Нет ответа';$('deviceHealth').classList.remove('healthy');}}
    finally{refreshing=false;}
}
async function save(){
    if(busy||!config)return;busy=true;generation++;document.querySelector('main').inert=true;
    try{
        const candidate=collect();
        if(candidate.network.ssid&&candidate.network.ssid!==config.network.ssid&&!('password' in candidate.network))throw Error('Введите пароль новой сети или укажите, что сеть открытая.');
        for(const s of candidate.sites){if(protocol(s.url)==='—')throw Error('LED '+s.led+': введите HTTP/HTTPS-адрес или IPv4.');}
        const r=await request('/api/config',candidate);
        delete candidate.network.password;delete candidate.admin.password;config=candidate;
        rememberSites();latest=null;fill();if(manualToastPending){manualToastPending=false;dismissToast('refresh');}message(translate(r.message));
        if(!r.message.includes('restart')){busy=false;await refresh();}
    }catch(e){message(translate(e.message),true);}
    finally{busy=false;document.querySelector('main').inert=false;}
}
for(const b of document.querySelectorAll('nav button'))b.onclick=()=>{document.querySelectorAll('nav button').forEach(x=>x.classList.toggle('active',x===b));document.querySelectorAll('main section').forEach(x=>x.hidden=x.id!==b.dataset.tab);if(b.dataset.tab==='dashboard'||b.dataset.tab==='system')refresh();};
for(const b of document.querySelectorAll('.save'))b.onclick=save;$('refresh').onclick=refresh;
$('refreshSites').onclick=async()=>{
    if(busy||manualRequest||!config||siteDirty()||!latest||!latest.wifi||latest.refresh_pending)return;
    manualRequest=true;generation++;updateEditor();
    try{
        const r=await request('/api/refresh',{});
        if(latest)latest.refresh_pending=true;
        manualToastPending=true;message(translate(r.message),false,'refresh',true);
    }catch(e){manualToastPending=false;message(translate(e.message),true,'refresh');}
    finally{manualRequest=false;updateEditor();await refresh();}
};
$('add').onclick=()=>{
    if(!config||config.sites.length>=Math.min(32,config.led.count))return;
    config.sites.push({name:'Ресурс',url:'',led:config.sites.length+1,enabled:true});renumber();renderSites();
    const inputs=$('results').querySelectorAll('.url-input');inputs[inputs.length-1].focus();
};
$('reset').onclick=async()=>{if(!confirm('Восстановить заводские настройки и перезапустить устройство?')||busy)return;busy=true;try{message(translate((await request('/api/reset',{})).message));}catch(e){message(translate(e.message),true);}finally{busy=false;}};
(async()=>{try{config=await request('/api/config');rememberSites();fill();await refresh();setInterval(()=>{if(!$('dashboard').hidden||!$('system').hidden||manualToastPending)refresh();},5000);}catch(e){message(translate(e.message),true);}})();
