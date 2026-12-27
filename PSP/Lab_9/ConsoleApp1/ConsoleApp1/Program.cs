using System.Collections;

public static class DifferedException
{
    public static IEnumerable<bool> NextCheck(this IEnumerable<int> source)
    {
        return new NextCheckEnumerable(source);
    }
}

public class NextCheckEnumerable : IEnumerable<bool>
{
    private readonly IEnumerable<int> _source;

    public NextCheckEnumerable(
        IEnumerable<int> source)
    {
        _source = source;
    }

    public IEnumerator<bool> GetEnumerator()
    {
        return new NextCheckEnumerator(_source.GetEnumerator());
    }

    IEnumerator IEnumerable.GetEnumerator()
    {
        return GetEnumerator();
    }
}

public class NextCheckEnumerator : IEnumerator<bool>
{
    private readonly IEnumerator<int> _enumerator;

    public bool Current { get; private set; } = default!;

    object IEnumerator.Current => Current;

    public NextCheckEnumerator(IEnumerator<int> enumerator)
    {
        _enumerator = enumerator;
    }

    public bool MoveNext()
    {
        if (_enumerator.MoveNext())
        {
            Current = NextCheck(_enumerator.Current);
            return true;
        }
        return false;
    }

    private bool NextCheck(int current)
    {
        return current % 2 == 0;
    }

    public void Reset()
    {
        throw new NotSupportedException();
    }

    public void Dispose()
    {
        _enumerator.Dispose();
    }
}