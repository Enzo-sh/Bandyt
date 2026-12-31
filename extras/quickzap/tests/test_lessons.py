import json
import unittest
from unittest import mock

from quickzap import db, lessons, memory, sources, verify
from quickzap.ollama import OllamaClient
from tests.test_memory import MemoryCase

PAGE = "El cerro Azul queda en el valle. Su cumbre está a 2345 metros sobre el nivel del mar."


def model(**replies):
    """Answers each kind of request by the first field of its schema."""
    def ask(self, name, prompt, schema, **k):
        r = replies.get(next(iter(schema["properties"])), {})
        return json.dumps(r(prompt) if callable(r) else r)
    return mock.patch("quickzap.ollama.OllamaClient.ask", ask)


SUPPORTS = {"verdict": "supports", "quote": "Su cumbre está a 2345 metros sobre el nivel del mar"}
LESSON = {"corrects": True, "question": "¿Qué altura tiene el cerro Azul?", "answer": "El cerro Azul mide 2345 metros"}
RESULTS = [{"title": "Cerro", "url": "https://turismo.gob.ar/cerro", "text": "x"}, {"title": "Foro", "url": "https://foro.test/1", "text": "mide 900"},
           {"title": "Universidad", "url": "https://geo.edu.ar/cerro", "text": "x"}]


class SourceTests(MemoryCase):
    def test_which_sites_count(self):
        for good in ("https://www.argentina.gob.ar/x", "https://uba.edu.ar/", "https://ox.ac.uk/", "https://www.who.int/es", "https://es.wikipedia.org/wiki/A", "https://www.bbc.com/mundo"):
            self.assertTrue(sources.trusted(good), good)
        for bad in ("https://foro.com/", "https://wikipedia.org.malo.com/", "https://gob.ar.malo.com/", "http://uba.edu.ar/", "https://127.0.0.1/", "https://localhost/", "file:///etc/passwd", "https://notbbc.com/"):
            self.assertFalse(sources.trusted(bad), bad)

    def test_user_can_add_sites(self):
        self.assertEqual(self.call("POST", "/api/settings", {"trusted_sites": ["mi-club.com.ar"]})[0], 200)
        self.assertTrue(sources.trusted("https://www.mi-club.com.ar/historia"))
        self.assertEqual(self.call("POST", "/api/settings", {"trusted_sites": ["https://x.com/a"]})[0], 400)

    def test_page_text(self):
        text = sources.html_to_text("<head><style>a{}</style></head><nav>Menú</nav><p>Uno&nbsp;dos</p><script>x=1</script><p>Tres</p>")
        self.assertEqual(text, "Uno dos\nTres")

    def test_gather_opens_only_reliable_sites(self):
        with mock.patch.object(sources, "read_page", return_value=PAGE) as read:
            found = sources.gather(RESULTS, "altura cerro azul")
        self.assertEqual(sorted(c.args[0] for c in read.call_args_list), ["https://geo.edu.ar/cerro", "https://turismo.gob.ar/cerro"])
        self.assertIn("2345", found[0]["text"])


class LessonTests(MemoryCase):
    def setUp(self):
        super().setUp()
        p = mock.patch.object(sources, "read_page", return_value=PAGE)
        p.start(); self.addCleanup(p.stop)

    def say(self, text, **extra):
        return self.stream("/api/chat", {"message": text, "can_search": True, **extra})

    def talk(self, reply="El cerro Azul mide 900 metros"):
        cid = db.create_conversation("x", "m")
        db.add_message(cid, "user", "¿Qué altura tiene el cerro Azul?")
        db.add_message(cid, "assistant", reply)
        return cid

    def test_correction_in_the_chat_is_learned_and_checked_in_reliable_sites(self):
        with model(corrects=LESSON, verdict=SUPPORTS):
            events = self.say("no, el cerro Azul mide 2345 metros", conversation_id=self.talk())
            lesson = next(e for e in events if e["type"] == "learning")
            self.assertEqual(memory.get_fact(lesson["id"])["status"], "pending")
            self.assertIn("being checked", self.fake.chat_calls[-1]["messages"][0]["content"])
            _, fact = self.call("POST", "/api/memory/facts/%d/check" % lesson["id"], {"results": RESULTS})
        self.assertEqual(fact["status"], "verified")
        self.assertEqual({e["site"] for e in fact["evidence"]}, {"turismo.gob.ar", "geo.edu.ar"})

    def test_second_correction_keeps_the_original_question(self):
        cid = self.talk()
        db.add_message(cid, "user", "no, mide 2300 metros"); db.add_message(cid, "assistant", "Gracias, lo anoto")
        with model(corrects={**LESSON, "question": ""}):
            events = self.say("no, el cerro Azul mide 2345 metros", conversation_id=cid)
        self.assertEqual(next(e for e in events if e["type"] == "learning")["question"], "¿Qué altura tiene el cerro Azul?")

    def test_ordinary_messages_do_not_reach_the_detector(self):
        with mock.patch("quickzap.ollama.OllamaClient.ask", side_effect=AssertionError):
            for text in ("gracias, muy bueno", "contame más del valle", "escribí un poema de la nieve"):
                self.assertNotIn("learning", [e["type"] for e in self.say(text, conversation_id=self.talk())])

    def test_complaints_and_inventions_are_not_lessons(self):
        invented = {**LESSON, "answer": "El cerro Azul mide 7777 metros"}
        for reply in ({"corrects": False, "question": "", "answer": ""}, invented, {"corrects": True, "question": "x", "answer": ""}):
            with model(corrects=reply):
                events = self.say("no, eso está mal", conversation_id=self.talk())
            self.assertNotIn("learning", [e["type"] for e in events])
        self.assertEqual(memory.list_facts(), [])

    def test_teaching_without_a_previous_answer(self):
        with model(corrects={"corrects": True, "question": "¿Quién creó Quickzap?", "answer": "Enzo creó Quickzap"}):
            self.assertIn("learning", [e["type"] for e in self.say("acordate de que Enzo creó Quickzap")])

    def test_private_conversation_learns_nothing(self):
        with model(corrects=LESSON):
            self.say("no, mide 2345 metros", conversation_id=self.talk(), learn=False)
        self.assertEqual(memory.list_facts(), [])

    def test_factual_question_asks_the_browser_to_search(self):
        events = self.say("¿Qué altura tiene el cerro Azul?")
        self.assertEqual([e["type"] for e in events], ["meta", "search"])
        cid = events[0]["conversation_id"]
        with mock.patch("quickzap.server.in_background") as later:
            events = self.say("¿Qué altura tiene el cerro Azul?", conversation_id=cid, results=RESULTS)
        self.assertEqual([u["url"] for u in events[0]["used"]], ["https://turismo.gob.ar/cerro", "https://geo.edu.ar/cerro"])
        self.assertIn("2345", self.fake.chat_calls[-1]["messages"][0]["content"])
        self.assertEqual([m["role"] for m in db.history(cid, 9)], ["user", "assistant"])
        later.assert_called_once()

    def test_no_search_for_what_is_already_known_or_personal(self):
        memory.set_status(memory.add_fact("¿Qué altura tiene el cerro Azul?", "2345 metros"), "verified")
        for text in ("¿Qué altura tiene el cerro Azul?", "¿cómo te llamás vos?", "hola", "resumí esto"):
            self.assertNotIn("search", [e["type"] for e in self.say(text)], text)
        db.update_settings({"check_online": False})
        self.assertNotIn("search", [e["type"] for e in self.say("¿Dónde queda el volcán Lanín?")])

    def test_without_reliable_results_it_says_so(self):
        self.say("¿Qué altura tiene el cerro Azul?", results=RESULTS[1:2])
        self.assertIn("found nothing useful", self.fake.chat_calls[-1]["messages"][0]["content"])

    def test_research_is_kept_only_when_proven_and_stable(self):
        found = [{**r, "full": PAGE} for r in (RESULTS[0], RESULTS[2])]
        keep = lambda q, found: lessons.keep_research(OllamaClient(), "m", q, "El cerro Azul mide 2345 metros [1]", found)
        with model(answer={"answer": "El cerro Azul mide 2345 metros"}, verdict=SUPPORTS):
            self.assertIsNone(keep("¿Qué altura tiene el cerro Azul?", found[:1]))
            self.assertEqual(memory.list_facts(), [])
            self.assertIsNone(keep("¿Cuál es el precio actual del cerro Azul?", found))
            self.assertEqual(keep("¿Qué altura tiene el cerro Azul?", found)["status"], "verified")
            self.assertIsNone(keep("¿Qué altura tiene el cerro Azul?", found))


if __name__ == "__main__":
    unittest.main()
