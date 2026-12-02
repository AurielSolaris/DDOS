import React from 'react'
import { Link, useParams } from '@tanstack/react-router'
import { ArrowRight } from 'lucide-react'
import { components } from './spec-data'

const source = 'https://github.com/AurielSolaris/DDOS/blob/main/'

function ComponentLink({ component, children }) {
    return <Link to="/docs/$component" params={{ component: component.id }}>{children ?? component.title}</Link>
}

export function Specification() {
    const { component } = useParams({ strict: false })
    const topic = components.find(entry => entry.id === component)

    return <section className="specification subpage shell">
        <header className="section-heading">
            <h1>DDOS specification</h1>
            <p>How the 32-bit guest boots, runs programs, stores data, and draws its desktop.</p>
        </header>
        <div className="specification-layout">
            <nav className="specification-nav" aria-label="Specification contents">
                <Link to="/docs" activeOptions={{ exact: true }}>Overview</Link>
                {components.map(entry => <ComponentLink key={entry.id} component={entry}/>)}
            </nav>
            {topic ? <article className="specification-article" aria-labelledby="component-heading">
                <h2 id="component-heading">{topic.title}</h2>
                <p>{topic.summary}</p>
                <h3>How it works</h3>
                <ol className="specification-flow">
                    {topic.flow.map(step => <li key={step}>{step}</li>)}
                </ol>
                <h3>Interfaces</h3>
                <dl className="specification-fields">
                    {topic.fields.map(([name, value]) => <div key={name}><dt>{name}</dt><dd>{value}</dd></div>)}
                </dl>
                {topic.limits && <><h3>Current limits</h3><p>{topic.limits}</p></>}
                <h3>Source files</h3>
                <ul className="specification-sources">
                    {topic.sources.map(path => <li key={path}><a href={source + path}><code>{path.split('#')[0]}</code></a></li>)}
                </ul>
            </article> : component ? <article className="specification-article">
                <h2>Component not found</h2>
                <p><Link to="/docs">Browse the specification</Link></p>
            </article> : <div className="specification-index">
                {components.map(entry => <article key={entry.id} className="glass-card">
                    <h2><ComponentLink component={entry}>{entry.title}<ArrowRight size={17}/></ComponentLink></h2>
                    <p>{entry.summary}</p>
                </article>)}
            </div>}
        </div>
    </section>
}
