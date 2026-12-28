// The text of ui.css as a string, for the page to put in a style element. The test checks the two are equal.
export const UI_CSS = `/* The panel of the web game. Colours are from art/palette.json (the test checks them). One look for each side:
   the class on the panel says which. Exported as text by web/ui-css.js: keep the two equal (the test checks). */
.mn-root { position: relative; display: flex; flex-direction: row; width: 100%; height: 100%; min-width: 0; min-height: 0; }
.mn-root > canvas:not(.mn-overlay) { flex: 1 1 auto; min-width: 0; min-height: 0; }
.mn-overlay { position: absolute; left: 0; top: 0; pointer-events: none; }
.mn-panel { flex: 0 0 300px; box-sizing: border-box; display: flex; flex-direction: column; gap: 6px; padding: 8px;
  overflow-y: auto; font: 14px/1.25 Verdana, Arial, sans-serif; color: #f4f8ff; background: #161b2e; border-left: 3px solid #1f93a8; }
.mn-quorum { background: #161b2e; border-left-color: #1f93a8; color: #b7c2d1; }
.mn-mandate { background: #2f2d36; border-left-color: #d07a1a; color: #f4f8ff; }
.mn-remnant { background: #4a2417; border-left-color: #8a4a28; color: #f4f8ff; }
.mn-mini { width: 160px; height: 160px; align-self: center; background: #0b0d17; border: 1px solid #56617d; image-rendering: pixelated; }
.mn-panel > * { flex-shrink: 0; }   /* the panel scrolls; its parts keep their size (the selection picture stays in its box) */
.mn-stock { display: flex; flex-wrap: wrap; gap: 4px 10px; font-weight: bold; }
.mn-sand { color: #ffc648; }
.mn-he { color: #a45fd0; }
.mn-pow { color: #6fe3ea; }
.mn-short .mn-pow { color: #d8372f; }
.mn-hint { min-height: 2.5em; color: #ffc648; }
.mn-what { min-height: 1.4em; color: #f4f8ff; }
.mn-sel { display: flex; flex-direction: column; gap: 3px; min-height: 0; }
.mn-title { font-weight: bold; text-transform: uppercase; letter-spacing: 1px; }
.mn-line { color: #b7c2d1; }
.mn-head { font-weight: bold; border-bottom: 1px solid #56617d; padding-bottom: 2px; }
.mn-cmd, .mn-build { display: flex; flex-direction: column; gap: 4px; }
.mn-btn { display: flex; align-items: center; gap: 6px; box-sizing: border-box; width: 100%; padding: 4px 6px; cursor: pointer;
  font: inherit; text-align: left; color: inherit; background: #38415c; border: 1px solid #56617d; }
.mn-btn:hover { border-color: #6fe3ea; }
.mn-btn.on, .mn-item.mn-on { border-color: #ffc648; box-shadow: inset 0 0 0 1px #ffc648; }
.mn-off .mn-pic { opacity: 0.5; }                 /* the picture dims; the text keeps its contrast, the reason stays readable */
.mn-off .mn-name, .mn-off .mn-cost { color: #8390a8; }
.mn-item .mn-txt { display: flex; flex-direction: column; min-width: 0; }
.mn-name { font-weight: bold; }
.mn-cost { color: #b7c2d1; }   /* the panel's size (14 px, 16 px wide, 13 px on a phone) */
.mn-why { color: #ffc648; }
.mn-pic { flex: 0 0 auto; image-rendering: pixelated; background-repeat: no-repeat; }
.mn-nopic { background: #0b0d17; }
.mn-bar { height: 4px; width: 100%; background: #0b0d17; border: 1px solid #56617d; box-sizing: border-box; }
.mn-bar-in { height: 100%; background: #6fe3ea; }
.mn-msgs { display: flex; flex-direction: column; gap: 2px; min-height: 2em; color: #f4f8ff; }
.mn-msg { border-left: 2px solid #d07a1a; padding-left: 4px; }
.mn-tools { display: flex; gap: 6px; }
.mn-tools .mn-btn { justify-content: center; text-align: center; }
@media (min-width: 1600px) {
  .mn-panel { flex-basis: 360px; font-size: 16px; }
}
@media (max-height: 500px) {
  .mn-btn { min-height: 44px; }                   /* a phone on its side: 44 px buttons too */
}
@media (max-width: 720px) {
  .mn-root { flex-direction: column; }
  .mn-panel { flex: 0 0 auto; width: 100%; max-height: calc(45vh - 56px); font-size: 13px; border-left: 0; border-top: 3px solid #1f93a8; }   /* the top bar (6 + 44) and this panel: under 45 % of the height */
  /* the panel under the map, 324 px at 844 high: the small map and the words side by side, so the list shows its first rows */
  .mn-panel { display: grid; grid-template-columns: 120px minmax(0, 1fr); align-content: start; gap: 6px; }
  .mn-mini { width: 120px; height: 120px; grid-row: 1 / span 3; grid-column: 1; align-self: start; }
  .mn-stock, .mn-hint, .mn-what { grid-column: 2; }
  .mn-sel, .mn-cmd, .mn-build, .mn-msgs, .mn-tools { grid-column: 1 / -1; }
  .mn-sel { display: grid; grid-template-columns: auto minmax(0, 1fr); grid-auto-rows: 32px; gap: 0 8px; align-items: center; }
  .mn-sel > .mn-pic { grid-row: 1 / span 3; grid-column: 1; }   /* the picture (96 px at most) beside three rows of words */
  .mn-sel > .mn-title, .mn-sel > .mn-line { grid-column: 2; }
  .mn-sel > .mn-bar { grid-column: 1 / -1; }
  .mn-hint { min-height: 1.3em; }                  /* no empty line kept for a hint on a phone */
  .mn-what { min-height: 0; }
  .mn-btn { min-height: 44px; }                    /* a phone's buttons are at least 44 px high */
}
`;
