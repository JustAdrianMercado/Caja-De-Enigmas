# Panel de reportes del Proyecto Final

Panel estático con cuatro vistas y alertas. Consulta la
[API de reportes](../lambda-reportes/README.md) mediante GET. El navegador
actualiza los resultados cada 60 segundos con los últimos filtros aplicados.

## Prueba local con datos de ejemplo

Desde la raíz del repositorio, ejecutar:

```powershell
python reportes/servidor-demo.py
```

Abrir [la demo local](http://127.0.0.1:8074/). Se puede elegir otro puerto con
`--puerto`. El servidor local usa el **mismo handler de Lambda** con un
repositorio simulado. Así se prueban los filtros, las agregaciones y el
formato HTTP sin AWS. El encabezado indica **Datos de ejemplo**.
La demo trae partidas del 9 de diciembre, jugadores `lucia`, `ana`, `diego`
e `ines` y datos de las cajas 01 y 02.

## Conexión con DynamoDB

1. Cuando esté desplegada la Function URL, poner su dirección en `apiUrl`
   dentro de [config.js](config.js) y conservar `esEjemplo: false`.
2. Configurar el origen público del panel en el CORS de la Function URL.
   Para una prueba contra AWS desde localhost, el origen local debe estar
   autorizado. No se envían credenciales desde el navegador.
3. En **Settings → Pages**, seleccionar **GitHub Actions** como origen de
   publicación. Tras integrar el PR a `main`, ejecutar **Actions → Publicar
   panel de reportes → Run workflow** desde `main`. El
   [flujo de publicación](../.github/workflows/publicar-reportes.yml) empaqueta
   únicamente `index.html`, `estilos.css`, `panel.js`, `config.js` y
   `vendor/`. [Configuración de GitHub Pages](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site)
4. Elegir una caja real, el período en hora de La Paz y, si corresponde, la
   dificultad y el jugador. Validar los resultados contra DynamoDB antes de
   guardar evidencias. Si falla la API, el panel indica el error y conserva
   los últimos datos recibidos.

Las alertas cubren todas las cajas del período. Los otros indicadores se
limitan a la caja seleccionada. Los gráficos se dibujan con Chart.js 4.5.1.
Las tablas y los indicadores siguen disponibles si falla el gráfico.
[Integración de Chart.js](https://www.chartjs.org/docs/latest/getting-started/integration)

## Prueba local con la Function URL

Con la URL configurada en `config.js`, servir los archivos estáticos desde
la raíz del repositorio.

```powershell
python -m http.server 8076 --bind 127.0.0.1 --directory reportes
```

Abrir [el panel local](http://127.0.0.1:8076/) y confirmar que CORS permite
`http://127.0.0.1:8076` durante la prueba. Para conocer los filtros y valores
esperados, usar la [prueba con datos de DynamoDB](../lambda-reportes/README.md#prueba-con-dynamodb).
