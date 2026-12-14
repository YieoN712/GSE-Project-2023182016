"use strict";

const byId = (id) => document.getElementById(id);
const townSelect = byId("town");
const search = byId("search");
const residents = byId("residents");
const coordinate = new Intl.NumberFormat("ko-KR", { maximumFractionDigits: 1 });
const clock = new Intl.DateTimeFormat("ko-KR", { timeStyle: "medium" });
let latest;

function put(id, value) {
    byId(id).textContent = value;
}

function selectedTown() {
    return latest?.snapshot.towns.find((town) => town.id === townSelect.value);
}

function position(point, space) {
    const [x, y, z] = point.map((value) => coordinate.format(value));
    return `${space === "workshop" ? "실내" : "월드"} · X ${x} / Y ${y} / Z ${z}`;
}

function showResidents(town) {
    const query = search.value.trim().toLocaleLowerCase("ko-KR");
    const rows = town.npcs.filter((npc) =>
        [npc.name, npc.occupation, npc.alignment ?? "", npc.area, npc.activity, `#${npc.id}`]
            .some((value) => value.toLocaleLowerCase("ko-KR").includes(query)));
    const fragment = document.createDocumentFragment();
    for (const npc of rows) {
        const row = fragment.appendChild(document.createElement("tr"));
        const addCell = (main, detail) => {
            const cell = row.insertCell();
            cell.textContent = main;
            if (detail) {
                const note = cell.appendChild(document.createElement("small"));
                note.textContent = detail;
            }
            return cell;
        };
        addCell(npc.name, `#${npc.id}`);
        addCell(npc.occupation, npc.alignment);
        addCell(npc.present ? npc.area : "미도착",
            npc.present ? position(npc.position, npc.space) : "");
        addCell(npc.activity, position(npc.goal, npc.space));
        const state = addCell(npc.hostile ? "적대" : "비적대",
            !npc.present ? "방문 예정" : npc.moving ? "이동 중" : "정지");
        state.className = npc.hostile ? "hostile" : "friendly";
    }
    if (!rows.length) {
        const row = fragment.appendChild(document.createElement("tr"));
        const cell = row.insertCell();
        cell.colSpan = 5;
        cell.textContent = "표시할 NPC가 없습니다.";
    }
    residents.replaceChildren(fragment);
}

function render() {
    const town = selectedTown();
    byId("dashboard").hidden = !town;
    byId("empty").hidden = Boolean(town);
    if (!town) {
        put("empty", "표시할 마을이 없습니다.");
        return;
    }
    const { hour, paused } = latest.snapshot;
    const totalMinutes = Math.floor(hour * 60) % (24 * 60);
    const time = [Math.floor(totalMinutes / 60), totalMinutes % 60]
        .map((part) => String(part).padStart(2, "0")).join(":");
    const period = hour < 6 ? "새벽" : hour < 12 ? "오전" :
        hour < 18 ? "오후" : hour < 21 ? "저녁" : "밤";
    const activity = town.hostileMobs > 0 ? "마을 안에 적대 몹이 있습니다." :
        town.foodOpen || town.herbsOpen ? "시장의 노점이 영업 중입니다." :
        hour < 6 || hour >= 21 ? "시장이 닫힌 조용한 시간대입니다." :
        "시장 노점은 현재 닫혀 있습니다.";
    const open = [town.foodOpen ? "식료품" : "", town.herbsOpen ? "약초" : ""].filter(Boolean);
    const present = town.npcs.filter((npc) => npc.present);
    put("town-name", town.name);
    put("atmosphere", `${period} · ${activity}`);
    put("clock", paused ? `${time} (일시 정지)` : time);
    put("market", open.join(" · ") || "닫힘");
    put("lamps", `${town.lampsRepaired} / 2`);
    put("relay", town.relayFixed ? "복구됨" : "고장");
    put("people", `${present.length}명`);
    put("moving", `${present.filter((npc) => npc.moving).length}명`);
    put("mobs", `${town.mobs}마리 · 적대 ${town.hostileMobs}`);
    put("forest", `${town.nearbyMobs}마리 · 적대 ${town.nearbyHostileMobs}`);
    showResidents(town);
}

function updateConnection(failed = false) {
    const live = latest && !failed && Date.now() - latest.updatedAt < 5000;
    const message = live ? "실시간" : latest ? "마지막 상태 · 갱신 중단" : "연결 대기";
    if (byId("connection").textContent !== message) {
        put("connection", message);
    }
    byId("connection").classList.toggle("live", Boolean(live));
    if (latest) {
        put("updated", `마지막 갱신 ${clock.format(latest.updatedAt)}`);
    }
}

async function refresh() {
    try {
        const response = await fetch("/snapshot", { signal: AbortSignal.timeout(3000) });
        if (!response.ok) {
            if (!latest) {
                put("empty", response.status === 404 ? "게임의 첫 상태를 기다리는 중입니다." :
                    "게임 상태를 읽을 수 없습니다.");
            }
            updateConnection(true);
            return;
        }
        const next = await response.json();
        if (latest?.updatedAt !== next.updatedAt) {
            latest = next;
            const towns = latest.snapshot.towns;
            const previous = townSelect.value;
            const options = towns.map((town) => new Option(town.name, town.id));
            townSelect.replaceChildren(...options);
            if (towns.some((town) => town.id === previous)) {
                townSelect.value = previous;
            }
            townSelect.disabled = towns.length < 2;
            render();
        }
        updateConnection();
    } catch {
        updateConnection(true);
    } finally {
        setTimeout(refresh, 1000);
    }
}

townSelect.addEventListener("change", render);
search.addEventListener("input", () => {
    const town = selectedTown();
    if (town) {
        showResidents(town);
    }
});
refresh();
