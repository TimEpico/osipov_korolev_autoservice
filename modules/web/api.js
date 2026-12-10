(() => {
  if (location.hostname !== "localhost" && location.hostname !== "127.0.0.1") return;

  const originalSetItem = localStorage.setItem.bind(localStorage);
  let loading = true;

  localStorage.setItem = (name, value) => {
    originalSetItem(name, value);
    if (name === key && !loading) {
      fetch("/api/state", {
        method: "PUT",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ cars: data }),
      }).catch(() => {
        $("notice").textContent = "Не удалось сохранить данные в SQLite.";
      });
    }
  };

  fetch("/api/state")
    .then((response) => {
      if (!response.ok) throw new Error("API " + response.status);
      return response.json();
    })
    .then((state) => {
      if (Array.isArray(state.cars) && state.cars.length) {
        data = state.cars;
        index = Math.min(index, data.length - 1);
        render();
      }
    })
    .catch(() => {
      $("notice").textContent = "SQLite API недоступен. Используется локальное хранилище браузера.";
    })
    .finally(() => {
      loading = false;
    });
})();
