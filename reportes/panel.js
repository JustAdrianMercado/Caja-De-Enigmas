"use strict";

const INTERVALO_ACTUALIZACION_MS = 60_000;
const MS_POR_SEGUNDO = 1_000;
const ZONA = "America/La_Paz";
const DIFICULTADES = { facil: "Fácil", normal: "Normal", dificil: "Difícil" };
const DESAFIOS = { memoria: "Memoria", distancia: "Distancia", luz: "Luz" };
const ORIGENES = { voz: "Voz", edge: "ESP32", nube: "Nube" };
const METRICAS = {
  rondaMaxima: "Ronda máxima",
  aciertos: "Aciertos",
  tiempoRespuestaMedioMs: "Tiempo de respuesta (ms)",
  objetivosLogrados: "Objetivos logrados",
  errorMedioMm: "Error medio (mm)",
  tiempoMedioObjetivoMs: "Tiempo por objetivo (ms)",
  perdidasEstabilidad: "Pérdidas de estabilidad",
  reaccionMediaMs: "Reacción media (ms)",
  reaccionMinimaMs: "Reacción mínima (ms)",
  reaccionMaximaMs: "Reacción máxima (ms)",
  anticipaciones: "Anticipaciones",
  tardias: "Respuestas tardías",
};
const COLORES = { verde: "#0a7961", claro: "#b8ded0", azul: "#537a9c" };
const NUMEROS = new Intl.NumberFormat("es-BO", { maximumFractionDigits: 2 });
const FECHA = new Intl.DateTimeFormat("es-BO", {
  dateStyle: "short", timeStyle: "short", timeZone: ZONA,
});
const HORA = new Intl.DateTimeFormat("es-BO", {
  hour: "2-digit", minute: "2-digit", second: "2-digit", hourCycle: "h23", timeZone: ZONA,
});
const CONFIGURACION = globalThis.CONFIG_REPORTES || {};
const formulario = document.getElementById("filtros");
const botonActualizar = document.getElementById("actualizar");
const pestanas = [...document.querySelectorAll('[role="tab"]')];
const graficos = new Map();
let vistaActiva = "resumen";
let filtrosAplicados;
let solicitudActiva;
let datosActuales;

function elemento(etiqueta, texto, clase) {
  const nodo = document.createElement(etiqueta);
  if (texto !== undefined) nodo.textContent = texto;
  if (clase) nodo.className = clase;
  return nodo;
}

function mostrar(id, ...nodos) {
  document.getElementById(id).replaceChildren(...nodos);
}

function numero(valor) {
  return Number.isFinite(valor) ? NUMEROS.format(valor) : "—";
}

function porcentaje(valor) {
  return Number.isFinite(valor) ? `${numero(valor)} %` : "—";
}

function segundos(valor) {
  return Number.isFinite(valor) ? `${numero(valor / MS_POR_SEGUNDO)} s` : "—";
}

function fecha(valor) {
  const instante = new Date(valor?.split("#")[0] || "");
  return Number.isNaN(instante.valueOf()) ? "—" : FECHA.format(instante);
}

function tabla(titulo, columnas, filas, mensaje = "No hay registros para estos filtros.") {
  if (!filas.length) return elemento("p", mensaje, "vacio");
  const contenedor = elemento("div", undefined, "tabla-desplazable");
  const rejilla = elemento("table");
  rejilla.append(elemento("caption", titulo, "solo-lectores"));
  const encabezado = rejilla.createTHead().insertRow();
  columnas.forEach((columna) => {
    const celda = elemento("th", columna);
    celda.scope = "col";
    encabezado.append(celda);
  });
  const cuerpo = rejilla.createTBody();
  filas.forEach((fila) => {
    const r = cuerpo.insertRow();
    fila.forEach((valor) => {
      const celda = r.insertCell();
      celda.textContent = typeof valor === "number" ? numero(valor) : valor;
    });
  });
  contenedor.append(rejilla);
  return contenedor;
}

function definiciones(pares, clase) {
  const lista = elemento("dl", undefined, clase);
  for (const [nombre, valor] of pares) {
    lista.append(elemento("dt", nombre), elemento("dd", valor));
  }
  return lista;
}

function tarjeta(titulo) {
  const caja = elemento("section", undefined, "subtarjeta");
  caja.append(elemento("h3", titulo));
  return caja;
}

function barra(valor, maximo, etiqueta) {
  const progreso = elemento("progress");
  progreso.max = maximo;
  progreso.value = valor;
  progreso.setAttribute("aria-label", etiqueta);
  return progreso;
}

function mostrarResumen(datos) {
  const r = datos.rendimientoGeneral;
  const indicadores = [
    ["Partidas terminadas", numero(r.partidas)],
    ["Jugadores", numero(r.jugadores)],
    ["Tasa de victoria", porcentaje(r.tasaVictoriaPorcentaje)],
    ["Tiempo medio de victoria", segundos(r.tiempoMedioVictoriaMs)],
  ];
  mostrar("indicadores", ...indicadores.map(([etiqueta, valor]) => {
    const indicador = elemento("div", undefined, "tarjeta indicador");
    indicador.append(elemento("dt", etiqueta), elemento("dd", valor));
    return indicador;
  }));
  const filas = Object.entries(DIFICULTADES)
    .filter(([id]) => !datos.filtros.dificultad || id === datos.filtros.dificultad)
    .map(([id, etiqueta]) => [etiqueta, r.porDificultad[id].ganada, r.porDificultad[id].perdida]);
  mostrar("resultados", tabla("Partidas por dificultad", ["Dificultad", "Ganadas", "Perdidas"], filas));
  const lista = elemento("ul", undefined, "listado-origen");
  const total = Object.values(r.eventosPorOrigen).reduce((a, b) => a + b, 0);
  Object.entries(ORIGENES).forEach(([id, etiqueta]) => {
    const fila = elemento("li");
    const cantidad = r.eventosPorOrigen[id];
    fila.append(elemento("span", etiqueta), barra(cantidad, Math.max(total, 1), `Eventos de ${etiqueta}`),
      elemento("strong", numero(cantidad)));
    lista.append(fila);
  });
  mostrar("origenes", lista);
  mostrar("alertas", tabla("Alertas de conectividad", ["Caja", "Alerta", "Última lectura", "Sin reportar"],
    datos.alertas.map((a) => [
      a.thingName, fecha(a.ts), a.ultimaLectura ? fecha(a.ultimaLectura) : "Sin lectura registrada",
      Number.isFinite(a.minutosSinReporte) ? `${numero(a.minutosSinReporte)} min` : "—",
    ]), "No hay alertas en el período consultado."));
}

function mostrarRanking(datos) {
  const tarjetas = Object.entries(DIFICULTADES)
    .filter(([id]) => !datos.filtros.dificultad || id === datos.filtros.dificultad)
    .map(([id, etiqueta]) => {
      const caja = tarjeta(etiqueta);
      caja.append(tabla(`Ranking en dificultad ${etiqueta}`, ["Puesto", "Jugador", "Puntaje", "Duración"],
        datos.ranking[id].map((p) => [p.puesto, p.jugador, p.score, segundos(p.duracionMs)])));
      return caja;
    });
  mostrar("ranking-tablas", ...tarjetas);
}

function tarjetasDesafios(porDesafio) {
  return Object.entries(DESAFIOS).map(([id, etiqueta]) => {
    const caja = tarjeta(etiqueta);
    const datos = porDesafio[id];
    caja.append(definiciones([
      ["Completadas", `${numero(datos.completadas)} de ${numero(datos.intentadas)}`],
      ["Tasa de éxito", porcentaje(datos.tasaExitoPorcentaje)],
      ["Tiempo medio", segundos(datos.tiempoMedioMs)],
    ], "mini-datos"));

    const detalles = elemento("details");
    detalles.append(elemento("summary", "Ver etapas y métricas"));
    detalles.append(tabla(`Etapas de ${etiqueta}`, ["Etapa", "Éxito", "Tiempo"],
      datos.porEtapa.map((e) => [e.etapa, porcentaje(e.tasaExitoPorcentaje), segundos(e.tiempoMedioMs)])));
    const metricas = Object.entries(datos.metricasPromedio)
      .map(([clave, valor]) => [METRICAS[clave] || clave, numero(valor)]);
    detalles.append(tabla(`Métricas de ${etiqueta}`, ["Métrica", "Promedio"], metricas,
      "No hay mediciones adicionales."));
    caja.append(detalles);
    return caja;
  });
}

function mostrarProgreso(datos) {
  mostrar("etapas", ...datos.progreso.porEtapa.map((e) => {
    const caja = tarjeta(`Etapa ${e.etapa}`);
    caja.classList.add("etapa");
    caja.append(elemento("p", porcentaje(e.porcentajeCompletado), "proporcion"));
    if (Number.isFinite(e.porcentajeCompletado)) {
      caja.append(barra(e.porcentajeCompletado, 100, `Etapa ${e.etapa} completada`));
    }
    caja.append(elemento("p", `${numero(e.completadas)} partidas completaron la etapa`, "nota"));
    return caja;
  }));
  mostrar("desafios", ...tarjetasDesafios(datos.progreso.porDesafio));
}

function mostrarJugador(evolucion) {
  document.getElementById("jugador-desafios").hidden = !evolucion;
  if (!evolucion) {
    mostrar("evolucion-resumen", elemento("p", "Aplica un filtro de jugador para ver su evolución.", "vacio"));
    mostrar("evolucion-tabla");
    mostrar("evolucion-desafios");
    return;
  }
  const record = evolucion.record;
  if (record) {
    const ficha = elemento("div", undefined, "ficha-record");
    ficha.append(elemento("strong", evolucion.jugador),
      elemento("span", `Récord del período: ${numero(record.score)} puntos`),
      elemento("span", DIFICULTADES[record.dificultad]));
    mostrar("evolucion-resumen", ficha);
  } else {
    mostrar("evolucion-resumen", elemento("p", `Sin partidas para ${evolucion.jugador}.`, "vacio"));
  }
  mostrar("evolucion-tabla", tabla("Partidas del jugador", ["Fecha", "Dificultad", "Resultado", "Puntaje", "Duración"],
    evolucion.partidas.map((p) => [
      fecha(p.tsFin), DIFICULTADES[p.dificultad], p.resultado === "ganada" ? "Ganada" : "Perdida",
      p.score, segundos(p.duracionMs),
    ])));
  mostrar("evolucion-desafios", ...tarjetasDesafios(evolucion.porDesafio));
}

function actualizarGrafico(id, tipo, etiquetas, series) {
  const contenedor = document.getElementById(id);
  const anterior = graficos.get(id);
  anterior?.destroy();
  graficos.delete(id);
  contenedor.hidden = !globalThis.Chart || !etiquetas.length;
  if (contenedor.hidden) return;
  const grafico = new globalThis.Chart(contenedor.querySelector("canvas"), {
    type: tipo,
    data: { labels: etiquetas, datasets: series },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      animation: false,
      plugins: { legend: { position: "bottom", labels: { boxWidth: 12 } } },
      scales: { y: { beginAtZero: true, ticks: { precision: 0 } } },
    },
  });
  graficos.set(id, grafico);
}

function graficarVista() {
  if (!datosActuales) return;
  if (vistaActiva === "resumen") {
    const datos = datosActuales.rendimientoGeneral;
    const dificultades = Object.keys(DIFICULTADES).filter(
      (id) => !datosActuales.filtros.dificultad || id === datosActuales.filtros.dificultad,
    );
    actualizarGrafico("grafico-resultados", "bar", datos.partidas ? dificultades.map((id) => DIFICULTADES[id]) : [], [
      { label: "Ganadas", data: dificultades.map((id) => datos.porDificultad[id].ganada), backgroundColor: COLORES.verde, borderRadius: 5 },
      { label: "Perdidas", data: dificultades.map((id) => datos.porDificultad[id].perdida), backgroundColor: COLORES.claro, borderRadius: 5 },
    ]);
  }
  if (vistaActiva === "jugador") {
    const partidas = datosActuales.evolucionIndividual?.partidas || [];
    actualizarGrafico("grafico-evolucion", "line", partidas.map((p) => fecha(p.tsFin)),
      [{ label: "Puntaje", data: partidas.map((p) => p.score), borderColor: COLORES.verde, backgroundColor: COLORES.azul }]);
  }
}

function renderizar(datos) {
  datosActuales = datos;
  mostrarResumen(datos);
  mostrarRanking(datos);
  mostrarProgreso(datos);
  mostrarJugador(datos.evolucionIndividual);
  graficarVista();
  // Mantener nombres ya conocidos cuando una consulta individual reduce el ranking.
  const jugadores = document.getElementById("jugadores");
  const nombres = new Set([...jugadores.options].map((o) => o.value));
  Object.values(datos.ranking).flat().forEach((p) => nombres.add(p.jugador));
  jugadores.replaceChildren(...[...nombres].sort().map((nombre) => new Option(nombre, nombre)));
  const { thing, desde, hasta, dificultad, jugador } = datos.filtros;
  const alcance = [thing, `${fecha(desde)} a ${fecha(hasta)}`, DIFICULTADES[dificultad], jugador].filter(Boolean);
  document.getElementById("alcance").textContent = alcance.join(" · ");
}

function filtrosDelFormulario() {
  const campos = new FormData(formulario);
  const filtros = Object.fromEntries(campos);
  filtros.thing = filtros.thing.trim();
  filtros.jugador = filtros.jugador.trim().toLowerCase().normalize("NFD").replace(/\p{M}/gu, "");
  if (filtros.desde > filtros.hasta) {
    throw new Error("La fecha Desde debe ser anterior o igual a Hasta.");
  }
  if (filtros.jugador && !/^[a-z]{2,20}$/.test(filtros.jugador)) {
    throw new Error("El jugador debe tener entre 2 y 20 letras.");
  }
  return Object.fromEntries(Object.entries(filtros).filter(([, valor]) => valor));
}

function avisar(mensaje) {
  const aviso = document.getElementById("error");
  aviso.textContent = mensaje;
  aviso.hidden = !mensaje;
}

async function cargarReportes() {
  const estado = document.getElementById("estado");
  const vistas = document.getElementById("vistas");
  const url = new URL(CONFIGURACION.apiUrl, location.href);
  Object.entries(filtrosAplicados).forEach(([clave, valor]) => url.searchParams.set(clave, valor));
  solicitudActiva?.abort();
  const solicitud = new AbortController();
  solicitudActiva = solicitud;
  vistas.setAttribute("aria-busy", "true");
  estado.textContent = "Consultando reportes…";
  botonActualizar.disabled = true;
  avisar("");
  try {
    const respuesta = await fetch(url, { credentials: "omit", signal: solicitud.signal, cache: "no-store" });
    const tipo = respuesta.headers.get("content-type") || "";
    const datos = tipo.includes("application/json") ? await respuesta.json() : null;
    if (!respuesta.ok) throw new Error(datos?.error || `La API respondió con código ${respuesta.status}.`);
    if (!datos?.filtros || !datos.rendimientoGeneral || !datos.ranking || !datos.progreso || !Array.isArray(datos.alertas)) {
      throw new Error("La API no devolvió el formato esperado del reporte.");
    }
    if (solicitud.signal.aborted) return;
    renderizar(datos);
    const ahora = new Date();
    const marca = document.getElementById("ultima-actualizacion");
    marca.dateTime = ahora.toISOString();
    marca.textContent = HORA.format(ahora);
    estado.textContent = CONFIGURACION.esEjemplo
      ? "Demo local · Actualización automática cada 60 s"
      : "Actualización automática cada 60 s";
  } catch (error) {
    if (error.name === "AbortError" || solicitud.signal.aborted) return;
    estado.textContent = datosActuales ? "Se muestran los últimos datos recibidos." : "Sin datos del reporte.";
    avisar(error instanceof TypeError ? "No se pudo conectar con la API de reportes." : error.message);
  } finally {
    if (solicitudActiva === solicitud) {
      solicitudActiva = null;
      vistas.setAttribute("aria-busy", "false");
      botonActualizar.disabled = false;
    }
  }
}

function activarPestana(pestana) {
  vistaActiva = pestana.getAttribute("aria-controls");
  pestanas.forEach((boton) => {
    const activa = boton === pestana;
    boton.setAttribute("aria-selected", activa);
    boton.tabIndex = activa ? 0 : -1;
    document.getElementById(boton.getAttribute("aria-controls")).hidden = !activa;
  });
  graficarVista();
}

function hoyEnLaPaz() {
  const partes = new Intl.DateTimeFormat("es-BO", {
    year: "numeric", month: "2-digit", day: "2-digit", timeZone: ZONA,
  }).formatToParts(new Date());
  const campos = Object.fromEntries(partes.map(({ type, value }) => [type, value]));
  return `${campos.year}-${campos.month}-${campos.day}`;
}

function iniciar() {
  formulario.elements.desde.value = CONFIGURACION.desde || `${hoyEnLaPaz()}T00:00`;
  formulario.elements.hasta.value = CONFIGURACION.hasta || `${hoyEnLaPaz()}T23:59`;
  pestanas.forEach((pestana, i) => {
    pestana.addEventListener("click", () => activarPestana(pestana));
    pestana.addEventListener("keydown", (evento) => {
      const indices = {
        ArrowLeft: (i - 1 + pestanas.length) % pestanas.length,
        ArrowRight: (i + 1) % pestanas.length,
        Home: 0,
        End: pestanas.length - 1,
      };
      if (!Object.hasOwn(indices, evento.key)) return;
      evento.preventDefault();
      const destino = pestanas[indices[evento.key]];
      activarPestana(destino);
      destino.focus();
    });
  });
  formulario.addEventListener("submit", (evento) => {
    evento.preventDefault();
    if (!CONFIGURACION.apiUrl) return;
    try {
      filtrosAplicados = filtrosDelFormulario();
      cargarReportes();
    } catch (error) {
      avisar(error.message);
    }
  });
  if (!CONFIGURACION.apiUrl) {
    document.getElementById("estado").textContent = "Falta configurar la API de reportes.";
    document.getElementById("vistas").setAttribute("aria-busy", "false");
    avisar("Configura la Function URL en config.js o inicia la demo local.");
    return;
  }
  const fuente = document.getElementById("fuente");
  fuente.textContent = CONFIGURACION.esEjemplo ? "Datos de ejemplo" : "DynamoDB";
  fuente.classList.toggle("ejemplo", CONFIGURACION.esEjemplo === true);
  fuente.hidden = false;
  botonActualizar.addEventListener("click", () => cargarReportes());
  filtrosAplicados = filtrosDelFormulario();
  cargarReportes();
  setInterval(() => {
    if (!solicitudActiva) cargarReportes();
  }, INTERVALO_ACTUALIZACION_MS);
}

iniciar();
