const REFRESH_MS = 2000;

async function refresh() {
  const updated = document.getElementById("updated");
  const container = document.getElementById("sensors");

  try {
    const res = await fetch("/api/sensors", { cache: "no-store" });
    if (!res.ok) throw new Error("HTTP " + res.status);
    const data = await res.json();
    render(container, data.sensors);
    updated.textContent = "Обновлено: " + new Date().toLocaleTimeString();
  } catch (e) {
    container.innerHTML = '<div class="card error"><span class="value">—</span><span class="name">Ошибка связи с контроллером</span></div>';
    updated.textContent = "Нет связи";
  }
}

function render(container, sensors) {
  container.innerHTML = "";
  for (const s of sensors) {
    const card = document.createElement("div");
    card.className = "card" + (s.status === "error" ? " error" : "");

    let value = "—";
    if (s.value !== null && s.value !== undefined) {
      value = String(s.value);
      if (s.direction) value += " (" + s.direction + ")";
    }

    const name = document.createElement("span");
    name.className = "name";
    name.textContent = s.name;

    const val = document.createElement("span");
    val.className = "value";
    val.textContent = value;

    const unit = document.createElement("span");
    unit.className = "unit";
    unit.textContent = s.unit || "";

    card.appendChild(name);
    card.appendChild(val);
    card.appendChild(unit);
    container.appendChild(card);
  }
}

refresh();
setInterval(refresh, REFRESH_MS);
