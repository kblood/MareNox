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
.mn-pow { color: #6fe3ea; cursor: help; }
.mn-short .mn-pow { color: #d8372f; }
.mn-hint { min-height: 2.5em; color: #ffc648; }
.mn-hint.mn-red { color: #d8372f; font-weight: bold; }
.mn-what { min-height: 1.4em; color: #f4f8ff; }
.mn-sel { display: flex; flex-direction: column; gap: 3px; min-height: 0; }
.mn-sel-txt { display: flex; flex-direction: column; gap: 3px; min-width: 0; }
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
/* the chosen units' row (Attack, Stop, Clear): three equal buttons in a row */
.mn-orders { display: flex; gap: 6px; }
.mn-orders .mn-btn { flex: 1 1 0; width: auto; justify-content: center; text-align: center; }
/* the groups 1 2 3 on a touch screen (no keys there): 44 px buttons over a corner of the map, placed by ui.js (web/gbar.mjs).
   They show only where a screen is touched (any-pointer: coarse: a touch laptop too), upright and lying; ui.js hides them with nothing to do. */
.mn-group { position: absolute; z-index: 2; display: none; flex-direction: column; align-items: center; justify-content: center; gap: 0;
  box-sizing: border-box; width: 44px; height: 44px; min-width: 44px; min-height: 44px; padding: 0; margin: 0;
  font: bold 16px/1 Verdana, Arial, sans-serif; background: #38415c; touch-action: none; user-select: none; -webkit-touch-callout: none; }
.mn-group.mn-gempty { color: #8390a8; background: #0b0d17; border-style: dashed; }   /* an empty group looks empty */
.mn-gcount { font: bold 11px/1 Verdana, Arial, sans-serif; color: #ffc648; }        /* how many of its units live */
/* Cancel: over the lower edge of the map while a building is placed or a big weapon is aimed (ui.js puts it there) */
.mn-cancel { position: absolute; z-index: 1; transform: translate(-50%, -100%); box-sizing: border-box; min-width: 44px; min-height: 44px;
  padding: 4px 16px; font: bold 14px/1.25 Verdana, Arial, sans-serif; color: #f4f8ff; background: #38415c; border: 2px solid #d8372f; cursor: pointer; }
.mn-cancel:hover { border-color: #6fe3ea; }
@media (pointer: coarse) {
  .mn-btn { min-height: 44px; }                   /* a touch screen: the buttons are 44 px high */
}
@media (any-pointer: coarse) {
  .mn-group { display: flex; }                    /* a touch screen: the groups 1 2 3 (ui.js hides them when there is nothing to do) */
}
@media (min-width: 1600px) {
  .mn-panel { flex-basis: 360px; font-size: 16px; }
}
@media (max-height: 500px) {
  .mn-btn { min-height: 44px; }                   /* a phone on its side: 44 px buttons too */
}
/* a phone held up (a narrow window): the panel under the map; a phone on its side (a short window): the panel at the right.
   The small map floats left, the words run beside it, the chosen house's picture beside its name, the rows after. */
@media (max-width: 720px) {
  .mn-root { flex-direction: column; }
  .mn-panel { flex: 0 0 auto; width: 100%; max-height: calc(45vh - 56px); font-size: 13px; border-left: 0; border-top: 3px solid #1f93a8; }   /* the top bar (6 + 44) and this panel: under 45 % of the height */
}
@media (max-width: 720px), (max-height: 500px) {
  .mn-panel { display: block; }                    /* the parts flow: the map floats, the words beside it */
  .mn-panel > * + * { margin-top: 6px; }
  .mn-mini { float: left; width: 120px; height: 120px; margin: 0 8px 6px 0; align-self: auto; }
  .mn-sel { display: flex; flex-direction: row; align-items: center; gap: 8px; min-height: 0; }   /* the house's picture beside its name */
  .mn-hint { min-height: 1.3em; }                  /* no empty line kept for a hint on a phone */
  .mn-what { min-height: 0; }
  .mn-btn { min-height: 44px; }                    /* a phone's buttons are at least 44 px high */
}
@media (max-height: 500px) and (min-width: 721px) {
  .mn-mini { width: 100px; height: 100px; }        /* a phone on its side: the small map is 100 px */
}
`;
