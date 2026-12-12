package driftroom.runner;

import java.io.ByteArrayInputStream;
import java.io.DataInputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashSet;
import java.util.Set;

/**
 * Loads student classes after checking every class, method and field they refer to against a short
 * list. Anything a class file can call must appear in its constant pool, so reading that table is
 * enough; the code itself is not analysed.
 *
 * <p>This gives a clear message for things that would break replay or classroom use (files, clocks,
 * threads, exit). It is not a security boundary; see the README.
 */
final class Gate extends ClassLoader {
    static final class Refused extends RuntimeException {
        private static final long serialVersionUID = 1;
        Refused(String what) { super(what, null, false, false); }
    }

    private static final Set<String> LANG = Set.of("Object", "Math", "StrictMath", "String",
            "StringBuilder", "StringBuffer", "CharSequence", "Comparable", "Iterable", "Number",
            "Integer", "Double", "Long", "Float", "Short", "Byte", "Boolean", "Character", "Enum",
            "Record", "Throwable", "AssertionError", "System", "Error", "OutOfMemoryError",
            "StackOverflowError", "MatchException", "FunctionalInterface", "Override", "Deprecated",
            "invoke/StringConcatFactory", "invoke/LambdaMetafactory", "invoke/MethodHandles$Lookup",
            "invoke/MethodHandles", /* named by every class that joins strings; calling it is refused */
            "runtime/ObjectMethods", "runtime/SwitchBootstraps");
    private static final Set<String> UTIL = Set.of("ArrayList", "LinkedList", "List", "Map", "Map$Entry",
            "HashMap", "TreeMap", "LinkedHashMap", "HashSet", "TreeSet", "LinkedHashSet", "Set",
            "SortedMap", "SortedSet", "Deque", "ArrayDeque", "Queue", "PriorityQueue", "Stack",
            "Vector", "Arrays", "Collections", "Collection", "Iterator", "ListIterator", "Objects",
            "Optional", "OptionalDouble", "OptionalInt", "Random", "Comparator", "EnumMap", "BitSet",
            "Locale", "StringJoiner", "AbstractList", "AbstractMap");
    private static final Set<String> SDK = Set.of("driftroom/Vec3", "driftroom/Flyer", "driftroom/FlyerProgram");

    private final Path dir;
    final Set<String> studentClasses = new HashSet<>();
    boolean usesRandom;

    Gate(Path dir) {
        super(Gate.class.getClassLoader());
        this.dir = dir;
    }

    private Path file(String internalName) { return dir.resolve(internalName + ".class"); }

    @Override protected Class<?> loadClass(String name, boolean resolve) throws ClassNotFoundException {
        /* Student classes win over everything on the class path except the SDK and the JDK. */
        synchronized (getClassLoadingLock(name)) {
            Class<?> c = findLoadedClass(name);
            if (c != null) return c;
            if (!name.startsWith("java") && Files.isRegularFile(file(name.replace('.', '/')))) {
                return findClass(name);
            }
            return super.loadClass(name, resolve);
        }
    }

    @Override protected Class<?> findClass(String name) throws ClassNotFoundException {
        if (name.startsWith("driftroom.")) throw new Refused("package driftroom");
        byte[] code;
        try {
            code = Files.readAllBytes(file(name.replace('.', '/')));
            check(code);
        } catch (IOException e) {
            throw new ClassNotFoundException(name, e);
        }
        studentClasses.add(name);
        return defineClass(name, code, 0, code.length);
    }

    private void check(byte[] code) throws IOException {
        DataInputStream in = new DataInputStream(new ByteArrayInputStream(code));
        in.readInt();
        in.readInt();
        int n = in.readUnsignedShort();
        int[] tag = new int[n];
        int[] a = new int[n];
        int[] b = new int[n];
        String[] text = new String[n];
        for (int i = 1; i < n; i++) {
            tag[i] = in.readUnsignedByte();
            switch (tag[i]) {
                case 1 -> text[i] = in.readUTF();
                case 7, 8, 16, 19, 20 -> a[i] = in.readUnsignedShort();
                case 9, 10, 11, 12, 17, 18 -> { a[i] = in.readUnsignedShort(); b[i] = in.readUnsignedShort(); }
                case 15 -> { a[i] = in.readUnsignedByte(); b[i] = in.readUnsignedShort(); }
                case 3, 4 -> in.readInt();
                case 5, 6 -> { in.readLong(); i++; }
                default -> throw new IOException("constant tag " + tag[i]);
            }
        }
        for (int i = 1; i < n; i++) {
            if (tag[i] == 7) checkClass(text[a[i]]);
            if (tag[i] == 9 || tag[i] == 10 || tag[i] == 11) {
                checkMember(text[a[a[i]]], text[a[b[i]]], text[b[b[i]]]);
            }
        }
    }

    private void checkClass(String name) {
        if (name.startsWith("[")) {
            name = name.substring(name.lastIndexOf('[') + 1);
            if (!name.startsWith("L")) return;
            name = name.substring(1, name.length() - 1);
        }
        if (SDK.contains(name) || name.equals("java/io/PrintStream")) return;
        if (!name.startsWith("java") && Files.isRegularFile(file(name))) return;
        if (name.startsWith("java/util/function/") || name.startsWith("java/util/stream/")) return;
        if (name.startsWith("java/util/")) {
            String s = name.substring(10);
            if (UTIL.contains(s) || s.endsWith("Exception") && !s.contains("/")) return;
        }
        if (name.startsWith("java/lang/")) {
            String s = name.substring(10);
            if (LANG.contains(s) || s.endsWith("Exception") && !s.contains("/")) return;
        }
        throw new Refused(name.replace('/', '.'));
    }

    private void checkMember(String owner, String name, String type) {
        if (owner.equals("java/lang/System")
                && !Set.of("out", "err", "arraycopy", "lineSeparator").contains(name)) {
            throw new Refused("System." + name);
        }
        if (owner.startsWith("java/lang/invoke/MethodHandles")) throw new Refused("java.lang.invoke");
        if (owner.equals("java/io/PrintStream") && name.equals("<init>")) throw new Refused("java.io.PrintStream");
        if (name.equals("parallel") || name.equals("parallelStream")) throw new Refused(name);
        if (owner.equals("java/lang/Object") && Set.of("wait", "notify", "notifyAll").contains(name)) {
            throw new Refused(name);
        }
        /* Allowed, but worth a warning: these differ from run to run. */
        if (name.equals("random") && owner.endsWith("Math")) usesRandom = true;
        if (owner.equals("java/util/Random") && name.equals("<init>") && type.equals("()V")) usesRandom = true;
        if (owner.equals("java/util/Collections") && name.equals("shuffle")) usesRandom = true;
    }
}
