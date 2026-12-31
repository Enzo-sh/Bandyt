"""Learning from the conversation: notices when the user corrects an answer, and keeps what it researches."""
import json
import re

from . import memory, verify

# Cheap filter: only messages that sound like a correction (or "remember that...") are shown to the model.
_CORRECTS = re.compile(r"^\s*(no\b|nop|nah|mal\b|falso|incorrecto|error|wrong|incorrect)|\b(est[aá]s? (mal|equivocad\w+)|te equivocas(te)?|te confund\w+|"
                       r"eso no es|no es (as[ií]|cierto|verdad|correcto|un|una|el|la)|es falso|es incorrecto|es mentira|en realidad|la respuesta (correcta|es)|lo correcto es|"
                       r"corregi\w*|correcci[oó]n|that.?s (wrong|not (right|true))|you.?re wrong|actually|the (right|correct) answer)", re.I)
_TEACHES = re.compile(r"\b(acord[aá]te|record[aá]|aprend[eé]|anot[aá]|guard[aá]|ten[eé] en cuenta|sab[eé]|quiero que sepas|remember|learn|note) (de )?(que|that)\b", re.I)
_QUESTION = re.compile(r"\?|^\s*(qu[eé]|qui[eé]n(es)?|cu[aá]l(es)?|cu[aá]nt[oa]s?|cu[aá]ndo|d[oó]nde|c[oó]mo|por qu[eé]|what|who|when|where|which|how|why)\b", re.I)
_PERSONAL = re.compile(r"\b(mi|mis|yo|vos|tu|te|sos|my|your|you|chiste|poema|cuento|joke|poem|story)\b", re.I)
# What changes with time is looked up every time and never kept.
_CHANGES = re.compile(r"\b(hoy|ahora|actual\w*|[uú]ltim\w+|reciente\w*|precio\w*|cuesta|cotiza\w*|d[oó]lar|clima|tiempo hace|resultado\w*|president\w+|"
                      r"campe[oó]n\w*|edad|a[nñ]os tiene|today|now|current\w*|latest|price|weather|president|score)\b", re.I)

LESSON = {"type": "object", "required": ["corrects", "question", "answer"],
          "properties": {"corrects": {"type": "boolean"}, "question": {"type": "string"}, "answer": {"type": "string"}}}
SHORT = {"type": "object", "required": ["answer"], "properties": {"answer": {"type": "string"}}}


def worth_searching(text):
    """A question about the world, not about the user, the assistant or something to write."""
    return bool(_QUESTION.search(text)) and len(memory.terms(text)) >= 2 and not _PERSONAL.search(text) and len(text) < 400


def notice(client, model, history):
    """(question, answer) if the last message corrects or teaches something; otherwise None."""
    said = history[-1]["content"].strip()
    teaches = bool(_TEACHES.search(said))
    before = [m for m in history[:-1]]
    if len(said) > 1500 or not (teaches or (before and _CORRECTS.search(said))):
        return None
    asked = next((m["content"] for m in reversed(before) if m["role"] == "user" and not _CORRECTS.search(m["content"]) and not _TEACHES.search(m["content"])), "")
    replied = next((m["content"] for m in reversed(before) if m["role"] == "assistant"), "")
    prompt = ("A user talks with an assistant. Does the user's last message give a piece of information that corrects the assistant or that it "
              "should remember? A complaint, an opinion, an order or a question without the right information is not a correction.\n"
              "corrects: true or false.\nquestion: the complete question that the information answers, understandable on its own, in the user's language.\n"
              "answer: the right answer in one complete sentence, using only what the user said.\nAnswer only with JSON.\n\n"
              "User: %s\nAssistant: %s\nUser's last message: %s" % (asked[:600], replied[:900], said))
    try:
        d = json.loads(client.ask(model, prompt, LESSON))
        question, answer = str(d.get("question") or "").strip(), str(d.get("answer") or "").strip()
        if d.get("corrects") is not True or not answer:
            return None
    except (ValueError, AttributeError):
        return None
    # The model only rewrites: what it writes must come from the user.
    if not set(re.findall(r"\d+", answer)) <= set(re.findall(r"\d+", said + " " + asked)) or memory.coverage(memory.terms(answer), said + " " + asked) < 0.6:
        return None
    if not question or memory.coverage(memory.terms(question), " ".join((asked, replied, said))) < 0.5:
        question = asked
    if not question or memory.fold(question) == memory.fold(answer):
        return None
    return question[:1000], answer[:2000]


def keep_research(client, model, question, reply, found):
    """Stores what was answered with reliable sources, only if they prove it as strictly as a correction."""
    if _CHANGES.search(question) or any(memory.fit(question, f) == "yes" for f in memory.list_facts()):
        return None
    prompt = ("Copy from the reply the direct answer to the question, in one short sentence, without citations. If it does not answer it, "
              "leave it empty. Answer only with JSON.\n\nQuestion: %s\nReply: %s" % (question, reply[:1500]))
    try:
        answer = str(json.loads(client.ask(model, prompt, SHORT)).get("answer") or "").strip()
    except (ValueError, AttributeError):
        return None
    if not answer or len(answer) > 400 or memory.coverage(memory.terms(answer), reply) < 0.7:
        return None
    fid = memory.add_fact(question, answer, origin="research")
    for s in found[:3]:
        verdict, quote = verify.judge(client, model, question, answer, s["full"])
        memory.add_evidence(fid, verify.site_of(s["url"]), verdict, s["title"], s["url"], quote)
        fact = memory.get_fact(fid)
        if verify.decide(fact, verify.rivals_of(fact)) == "verified":
            return memory.set_status(fid, "verified")
    memory.delete_fact(fid)  # not proven: it is not worth keeping
    return None
