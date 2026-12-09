import json
import os
import sys
import textwrap
import threading
import types
from dataclasses import dataclass, field
from pathlib import Path

import pytest
import ssrjson

# pylint: disable=broad-exception-caught

IS_GIL_ENABLED = not hasattr(sys, "_is_gil_enabled") or sys._is_gil_enabled()  # pylint: disable=protected-access

SSRJSON_IS_FREETHREADING = ssrjson.get_current_features()["free_threading"]
SSRJSON_IS_LOCKFREE = ssrjson.get_current_features()["lockfree"]
SKIP_RW_RACE_TEST = IS_GIL_ENABLED or SSRJSON_IS_LOCKFREE
SKIP_RO_RACE_TEST = IS_GIL_ENABLED


class TestFreeThreading:
    @staticmethod
    def _default_threads() -> int:
        return min(8, max(2, os.cpu_count() or 2))

    @staticmethod
    def _iter_bench_sources():
        bench_dir = Path(__file__).resolve().parent.parent / "bench"
        files = sorted(bench_dir.glob("*.json"))
        assert files, f"No benchmark JSON files found under {bench_dir}"

        for path in files:
            data = path.read_bytes()
            yield path.name, data.decode("utf-8"), data

    @staticmethod
    def _run_in_threads(*, threads: int, loops: int, worker):
        barrier = threading.Barrier(threads)
        excs = []
        lock = threading.Lock()

        def wrapped_worker():
            try:
                barrier.wait()
                for _ in range(loops):
                    worker()
            except Exception as e:
                with lock:
                    excs.append(e)

        ts = [threading.Thread(target=wrapped_worker) for _ in range(threads)]
        for t in ts:
            t.start()
        for t in ts:
            t.join()

        if excs:
            raise excs[0]

    def test_abi_match(self):
        assert SSRJSON_IS_FREETHREADING == (not IS_GIL_ENABLED)

    def test_lockfree_flag(self):
        if SSRJSON_IS_LOCKFREE:
            assert SSRJSON_IS_FREETHREADING

    @pytest.mark.skipif(
        SKIP_RO_RACE_TEST,
        reason="GIL enabled",
    )
    def test_loads_correctness(self):
        threads = self._default_threads()
        loops = 20

        for name, as_str, as_bytes in self._iter_bench_sources():
            for source in (as_str, as_bytes):
                ref = ssrjson.loads(source)

                def worker(src=source, expected=ref, file=name):
                    got = ssrjson.loads(src)
                    assert got == expected, f"Mismatch in {file} ({type(src).__name__})"

                self._run_in_threads(threads=threads, loops=loops, worker=worker)

    @pytest.mark.skipif(
        SKIP_RO_RACE_TEST,
        reason="GIL enabled",
    )
    def test_dumps_correctness(self):
        threads = self._default_threads()
        loops = 20

        for name, as_str, as_bytes in self._iter_bench_sources():
            for source in (as_str, as_bytes):
                obj = ssrjson.loads(source)
                ref = ssrjson.dumps(obj)

                def worker(o=obj, expected=ref, file=name, src=source):
                    got = ssrjson.dumps(o)
                    assert got == expected, f"Mismatch in {file} ({type(src).__name__})"

                self._run_in_threads(threads=threads, loops=loops, worker=worker)

    @pytest.mark.skipif(
        SKIP_RO_RACE_TEST,
        reason="GIL enabled",
    )
    def test_dumps_to_bytes_correctness(self):
        threads = self._default_threads()
        loops = 20

        for name, as_str, as_bytes in self._iter_bench_sources():
            for source in (as_str, as_bytes):
                obj = ssrjson.loads(source)
                ref = ssrjson.dumps_to_bytes(obj)

                def worker(o=obj, expected=ref, file=name, src=source):
                    got = ssrjson.dumps_to_bytes(o)
                    assert got == expected, f"Mismatch in {file} ({type(src).__name__})"

                self._run_in_threads(threads=threads, loops=loops, worker=worker)

    @pytest.mark.skipif(
        SKIP_RW_RACE_TEST,
        reason="GIL enabled or lockfree build",
    )
    def test_encode_race_dumps(self):
        """Concurrent writer mutates a container while multiple threads call `ssrjson.dumps`.

        The test fails if any thread raises an exception or the process crashes.
        """
        shared = {"arr": [1, 2, 3], "map": {"x": 1}}
        excs = []

        def writer():
            try:
                for i in range(1000):
                    shared["arr"].append(i)
                    if shared["arr"]:
                        shared["arr"].pop(0)
                        shared["map"][f"k{i % 5}"] = i
                        # use pop with default to avoid KeyError due to races
                        shared["map"].pop(f"k{(i + 1) % 5}", None)
            except Exception as e:
                excs.append(e)

        def reader_dumps():
            try:
                for _ in range(1000):
                    ssrjson.dumps(shared)
            except Exception as e:
                excs.append(e)

        threads = []
        t = threading.Thread(target=writer)
        threads.append(t)
        t.start()

        for _ in range(6):
            t = threading.Thread(target=reader_dumps)
            threads.append(t)
            t.start()

        for t in threads:
            t.join()

        assert not excs, f"Exceptions occurred in threads: {excs}"

    @pytest.mark.skipif(
        SKIP_RW_RACE_TEST,
        reason="GIL enabled or lockfree build",
    )
    def test_encode_race_dumps_to_bytes(self):
        """Same as above but using `ssrjson.dumps_to_bytes`."""
        shared = {"arr": [1, 2, 3], "map": {"x": 1}}
        excs = []

        def writer():
            try:
                for i in range(1000):
                    shared["arr"].append(i)
                    if shared["arr"]:
                        shared["arr"].pop(0)
                    shared["map"][f"k{i % 5}"] = i
                    # use pop with default to avoid KeyError due to races
                    shared["map"].pop(f"k{(i + 1) % 5}", None)
            except Exception as e:
                excs.append(e)

        def reader_bytes():
            try:
                for _ in range(1000):
                    ssrjson.dumps_to_bytes(shared)
            except Exception as e:
                excs.append(e)

        threads = []
        t = threading.Thread(target=writer)
        threads.append(t)
        t.start()

        for _ in range(6):
            t = threading.Thread(target=reader_bytes)
            threads.append(t)
            t.start()

        for t in threads:
            t.join()

        assert not excs, f"Exceptions occurred in threads: {excs}"

    @pytest.mark.skipif(
        SKIP_RW_RACE_TEST,
        reason="GIL enabled or lockfree build",
    )
    def test_encode_race_container_shrink(self):
        """Containers that shrink while being encoded: the size must be read after the container is locked."""
        inner = list(range(64))
        d = {"k": 1}
        shared = [inner, {"d": inner, "e": d}, [inner], d]
        stop = threading.Event()
        excs = []

        def writer():
            try:
                while not stop.is_set():
                    inner.extend(range(64))
                    del inner[1:]
                    d.clear()
                    d["k"] = 1
            except Exception as e:
                excs.append(e)

        def reader(fn):
            try:
                for _ in range(20000):
                    json.loads(fn(shared))
            except Exception as e:
                excs.append(e)

        writers = [threading.Thread(target=writer) for _ in range(2)]
        readers = [
            threading.Thread(target=reader, args=(fn,))
            for fn in (ssrjson.dumps, ssrjson.dumps_to_bytes) * 2
        ]
        for t in writers + readers:
            t.start()
        for t in readers:
            t.join()
        stop.set()
        for t in writers:
            t.join()

        assert not excs, f"Exceptions occurred in threads: {excs}"

    @pytest.mark.skipif(SKIP_RW_RACE_TEST, reason="GIL enabled or lockfree build")
    @pytest.mark.filterwarnings("error::pytest.PytestUnhandledThreadExceptionWarning")
    def test_decode_race_bytearray_resize(self):
        """loads(bytearray) while other threads resize it: the input must be read as one consistent snapshot."""
        size = 64 << 10 if sys.maxsize <= 2**32 else 4 << 20
        big = b'"' + b"a" * size + b'"'
        small = b'"' + b"b" * 100 + b'"'
        ba = bytearray(big)
        stop = threading.Event()
        bad = []

        def writer():
            while not stop.is_set():
                for v in (small, big):
                    try:
                        ba[:] = v
                    except BufferError:
                        pass  # a reader is copying it right now

        def reader():
            try:
                for _ in range(300):
                    r = ssrjson.loads(ba)
                    if r != "b" * 100 and not (
                        len(r) == len(big) - 2 and r.count("a") == len(r)
                    ):
                        bad.append(r[:20])
            except Exception as e:
                bad.append(e)

        writers = [threading.Thread(target=writer) for _ in range(2)]
        readers = [threading.Thread(target=reader) for _ in range(4)]
        for t in writers + readers:
            t.start()
        for t in readers:
            t.join()
        stop.set()
        for t in writers:
            t.join()

        assert not bad, f"inconsistent reads: {bad[:3]}"

    def test_concurrent_first_compile(self):
        text = '{"b": [{"a": {"b": [], "n": 2}, "s": "x"}, {}], "n": 1}'
        for _ in range(5):
            # fresh classes each round; B finds A through the module globals
            @dataclass
            class B:
                a: "_ConcurrentA | None" = None
                s: str = ""

            @dataclass
            class A:
                b: list[B]
                n: int = 0

            globals()["_ConcurrentA"] = A
            expected = A([B(A([], 2), "x"), B()], 1)

            def worker():
                assert ssrjson.loads(text, type=A) == expected  # pylint: disable=cell-var-from-loop

            self._run_in_threads(threads=8, loops=50, worker=worker)
            schema = A.__dict__["__ssrjson_schema__"]
            ssrjson.loads(text, type=A)
            assert A.__dict__["__ssrjson_schema__"] is schema

    def test_compile_races_publish(self):
        # one thread publishes a schema while another's get_type_hints copies the same class dicts
        text = '{"b": [{"v": 1}], "leaf": {"v": 2}}'
        for _ in range(300):

            @dataclass
            class Leaf:
                v: int

            @dataclass
            class Base:
                b: list[Leaf] = field(default_factory=list)

            @dataclass
            class Top(Base):
                leaf: Leaf | None = None

            expected = Top([Leaf(1)], Leaf(2))

            def worker(top=Top, expected=expected):
                assert ssrjson.loads(text, type=top) == expected

            self._run_in_threads(threads=8, loops=1, worker=worker)

    def test_annotation_imports_module_compiling_in_import(self, tmp_path, monkeypatch):
        # X's annotation imports a module whose top level, run by another thread, calls loads(type=...)
        importing, evaluating = threading.Event(), threading.Event()
        sync = types.SimpleNamespace(importing=importing, evaluating=evaluating)
        monkeypatch.setitem(sys.modules, "_ssrjson_test_sync", sync)
        monkeypatch.syspath_prepend(str(tmp_path))
        (tmp_path / "_ssrjson_test_importer.py").write_text(
            textwrap.dedent("""
                from dataclasses import dataclass
                import ssrjson
                from _ssrjson_test_sync import importing, evaluating

                importing.set()
                evaluating.wait(10)

                @dataclass
                class Y:
                    a: int

                Y_VALUE = ssrjson.loads('{"a": 2}', type=Y)
            """)
        )

        @dataclass
        class X:
            v: "load_annotation()"

            def load_annotation():
                importing.wait(10)
                evaluating.set()
                import _ssrjson_test_importer  # noqa: F401

                return int

        results = {}

        def import_module():
            import _ssrjson_test_importer

            results["y"] = _ssrjson_test_importer.Y_VALUE

        def compile_x():
            results["x"] = ssrjson.loads('{"v": 1}', type=X)

        threads = [
            threading.Thread(target=f, daemon=True) for f in (import_module, compile_x)
        ]
        try:
            for t in threads:
                t.start()
            for t in threads:
                t.join(10)
            assert not any(t.is_alive() for t in threads), "deadlocked"
            assert results["x"].v == 1 and results["y"].a == 2
        finally:
            sys.modules.pop("_ssrjson_test_importer", None)
