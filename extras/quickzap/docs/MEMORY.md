# Memory: how Quickzap learns

The model's weights never change. What it learns is stored in `quickzap.db` and added to the prompt when a question needs it.

1. **Correction.** You say it in the chat ("no, it is 2345 metres"). A word filter discards ordinary messages; the model rewrites the rest as
   question and answer, using only what you said. It is saved as *pending* and is not used yet.
2. **Corroboration.** Quickzap compares it with reliable sites (`sources.py`) and with Wikipedia. The model reads each source, but its
   verdict only counts if it copies a sentence that really is in the source and that contains the figures of the correction.
3. **Decision.** *Verified* with Wikipedia, with two different sites, or if you confirm it. *Disputed* if a source or an already verified
   fact says otherwise. Only verified facts are used, in every conversation.

4. **Similar questions.** Once verified, the model writes up to six other ways of asking the same, which must keep its names and figures.
   A new question uses the correction if it matches one of them; if it is only close, the model says whether both ask the same, and when in
   doubt it is not used. A question with another name or figure is always a different one.

5. **Own research.** A factual question without a verified answer is searched on the web. Only reliable sites are opened, and the reply cites
   them. If the answer is proven as in step 3, it is kept. Prices, positions, results and anything that changes are looked up every time.

Limits: a small model can miss a valid proof (the correction stays pending and you can confirm it), and two sites can repeat the same
mistake. To check a correction, and to research questions, their words are sent to your search engine and Wikipedia; turn off `check_online` to avoid it.

| Endpoint | What it does |
|---|---|
| `GET /api/memory` | Facts with their evidence, and documents |
| `POST /api/memory/corrections` | `{question, answer, source?: {title, url, text}}` |
| `POST /api/memory/facts/<id>/confirm`, `/reject`, `/check` | Decide by hand or check again |
| `DELETE /api/memory/facts/<id>`, `/documents/<id>` | Forget |
| `POST /api/memory/facts/<id>/phrases`, `DELETE /api/memory/phrases/<id>` | Add or remove a way of asking it |
| `POST /api/memory/documents` | `{title, text, source?}` |
| `GET /api/memory/export`, `POST /api/memory/import` | Share verified facts; imported ones start as pending |
